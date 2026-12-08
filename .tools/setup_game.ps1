# Writes steam_appid.txt for the launcher and installs the SDK 2013 physics binaries. The retail L4D2
# directories are mounted by gameinfo.txt through |appid_550| search paths, not by links in game/.
#
#	.tools/setup_game.ps1

$ErrorActionPreference = 'Stop'

$Repo = Split-Path -Parent $PSScriptRoot
$Game = Join-Path $Repo 'game'

if ( ! ( Test-Path -LiteralPath $Game -PathType Container ) )
{
	New-Item -ItemType Directory -Path $Game | Out-Null
}

$appId = Join-Path $Game 'steam_appid.txt'
$appIdText = "550`n"
if ( ! ( Test-Path -LiteralPath $appId -PathType Leaf ) -or ( [IO.File]::ReadAllText( $appId ) -ne $appIdText ) )
{
	[IO.File]::WriteAllText( $appId, $appIdText )
	"wrote steam_appid.txt"
}

& ( Join-Path $PSScriptRoot 'setup_physics.ps1' )
