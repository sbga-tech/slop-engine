# Fetches the x64 phonon.dll the engine links through lib/common/x64/phonon.lib. That import library
# is byte-identical to the one in Valve's Steam Audio 2.0-beta.9 SDK, so the SDK's Windows/x64
# phonon.dll is the binary built for this tree. The 129 MB SDK archive is cached in %TEMP% and only
# the one DLL is extracted; runtime_dlls.sha256 records the DLL and is checked before use.
#
# steam_api64.dll is not fetched here either: networking runs on the Steamworks SDK 1.65
# import library, and its DLL is the one in that SDK's redistributable_bin/win64.
#
#	.tools/fetch_runtime.ps1
#	.tools/fetch_runtime.ps1 -Destination C:\tmp\bin -Archive D:\steamaudio_api_2.0-beta.9.zip

param(
	[string] $Destination = ( Join-Path ( Split-Path -Parent $PSScriptRoot ) 'game\bin\x64' ),
	[string] $Archive = ''
)

$ErrorActionPreference = 'Stop'

$Url = 'https://github.com/ValveSoftware/steam-audio/releases/download/v2.0-beta.9/steamaudio_api_2.0-beta.9.zip'
$Entry = 'steamaudio_api/bin/Windows/x64/phonon.dll'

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

$hashes = Read-Manifest ( Join-Path $PSScriptRoot 'runtime_dlls.sha256' )
if ( ! $hashes.ContainsKey( 'phonon.dll' ) )
{
	throw "runtime_dlls.sha256 has no phonon.dll"
}

if ( $Archive )
{
	$zip = $Archive
}
else
{
	$zip = Join-Path $env:TEMP 'steamaudio_api_2.0-beta.9.zip'
	if ( ! ( Test-Path -LiteralPath $zip -PathType Leaf ) )
	{
		"downloading $Url"
		( New-Object Net.WebClient ).DownloadFile( $Url, $zip )
	}
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$temp = Join-Path $env:TEMP 'phonon.dll'
$zipFile = [IO.Compression.ZipFile]::OpenRead( $zip )
try
{
	$entry = $zipFile.GetEntry( $Entry )
	if ( ! $entry )
	{
		throw "$Entry missing from $zip"
	}
	[IO.Compression.ZipFileExtensions]::ExtractToFile( $entry, $temp, $true )
}
finally
{
	$zipFile.Dispose()
}
Assert-Sha256 $temp $hashes['phonon.dll']

if ( ! ( Test-Path -LiteralPath $Destination -PathType Container ) )
{
	New-Item -ItemType Directory -Path $Destination | Out-Null
}
Copy-Item -LiteralPath $temp -Destination ( Join-Path $Destination 'phonon.dll' ) -Force
"wrote $( Join-Path $Destination 'phonon.dll' )"
