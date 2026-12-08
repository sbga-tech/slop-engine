# Installs the stock SDK 2013 MP physics binaries into game/bin/x64/sdk2013/, untouched. The vphysics
# shim of stage 1 is built against exactly these builds, so sdk2013_physics.sha256 records them and both
# the install and the copy are verified: a Steam update that changes either fails here, loudly, instead
# of pairing a new DLL with a shim built for the old one. It also writes the private assembly
# manifest beside them: the shim loads the stock physics inside an activation context, and that
# manifest is what binds it to this tier0.dll while the engine's own tier0.dll is already loaded.
#
#	.tools/setup_physics.ps1

param(
	[string] $SdkBin,
	[string] $Destination,
	[string] $Manifest
)

$ErrorActionPreference = 'Stop'

$Repo = Split-Path -Parent $PSScriptRoot
if ( ! $SdkBin )
{
	$SdkBin = 'C:\Program Files (x86)\Steam\steamapps\common\Source SDK Base 2013 Multiplayer\bin'
}
if ( ! $Destination )
{
	$Destination = Join-Path $Repo 'game/bin/x64/sdk2013'
}
if ( ! $Manifest )
{
	$Manifest = Join-Path $PSScriptRoot 'sdk2013_physics.sha256'
}

# vphysics.dll is the stock physics and reports through tier0.dll; both must travel together.
$Files = @( 'vphysics.dll', 'tier0.dll' )

# One `<sha256>  <name>` line per file, as sha256sum writes it.
function Read-Manifest
{
	param( [string] $Path )

	$hashes = @{}
	foreach ( $line in Get-Content -LiteralPath $Path )
	{
		if ( ! $line.Trim() )
		{
			continue
		}
		if ( $line -notmatch '^([0-9a-fA-F]{64})\s+\*?(.+?)\s*$' )
		{
			throw "bad line in ${Path}: $line"
		}
		$hashes[ $Matches[2].ToLowerInvariant() ] = $Matches[1].ToLowerInvariant()
	}

	return $hashes
}

function Get-Sha256
{
	param( [string] $Path )

	if ( ! ( Test-Path -LiteralPath $Path -PathType Leaf ) )
	{
		throw "missing $Path"
	}

	# Get-FileHash is missing from this box's Windows PowerShell, so hash through .NET directly.
	$algorithm = [Security.Cryptography.SHA256]::Create()
	$stream = [IO.File]::OpenRead( $Path )
	try
	{
		return -join ( $algorithm.ComputeHash( $stream ) | ForEach-Object { $_.ToString( 'x2' ) } )
	}
	finally
	{
		$stream.Dispose()
		$algorithm.Dispose()
	}
}

function Assert-Sha256
{
	param( [string] $Path, [string] $Expected )

	$actual = Get-Sha256 $Path
	if ( $actual -ne $Expected )
	{
		throw "SHA-256 mismatch for ${Path}: recorded $Expected, file has $actual"
	}
}

$hashes = Read-Manifest $Manifest
$sourceDirectory = Join-Path $SdkBin 'x64'
if ( ! ( Test-Path -LiteralPath $sourceDirectory -PathType Container ) )
{
	throw "no x64 binaries in $SdkBin; point -SdkBin at the SDK 2013 MP install's bin directory"
}
if ( ! ( Test-Path -LiteralPath $Destination -PathType Container ) )
{
	New-Item -ItemType Directory -Path $Destination | Out-Null
}

foreach ( $file in $Files )
{
	$recorded = $hashes[ $file.ToLowerInvariant() ]
	if ( ! $recorded )
	{
		throw "no SHA-256 recorded for $file in $Manifest"
	}

	$source = Join-Path $sourceDirectory $file
	Assert-Sha256 $source $recorded

	$target = Join-Path $Destination $file
	if ( ( Test-Path -LiteralPath $target -PathType Leaf ) -and ( ( Get-Sha256 $target ) -eq $recorded ) )
	{
		"$file already in place"
		continue
	}

	Copy-Item -LiteralPath $source -Destination $target -Force
	Assert-Sha256 $target $recorded
	"copied $file"
}

# The activation context's private assembly: one file named tier0.dll in a directory the shim points
# the loader at. Content-checked so a re-run leaves an identical file alone and a wrong one is fixed.
$Tier0AssemblyManifest = @(
	'<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
	'<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">'
	'  <assemblyIdentity type="win32" name="tier0" version="1.0.0.0" processorArchitecture="amd64"/>'
	'  <file name="tier0.dll"/>'
	'</assembly>'
)
$manifestPath = Join-Path $Destination 'tier0.manifest'
$existingManifest = @()
if ( Test-Path -LiteralPath $manifestPath -PathType Leaf )
{
	$existingManifest = @( Get-Content -LiteralPath $manifestPath )
}
if ( ( $existingManifest -join "`n" ) -ne ( $Tier0AssemblyManifest -join "`n" ) )
{
	Set-Content -LiteralPath $manifestPath -Value $Tier0AssemblyManifest -Encoding ASCII
	"wrote tier0.manifest"
}
else
{
	"tier0.manifest already in place"
}
