# Builds the runtime tree in game/: junctions to the retail L4D2 install, steam_appid.txt, and the SDK
# 2013 physics binaries. The retail directories stay read-only; only junctions and one small file are
# written. Re-running adds what is missing and touches nothing else.
#
#	.tools/setup_game.ps1

$ErrorActionPreference = 'Stop'

$Repo = Split-Path -Parent $PSScriptRoot
$Game = Join-Path $Repo 'game'
$Retail = 'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2'

# Every retail directory gameinfo.txt mounts. The mod directory left4slop2 is tracked, not linked.
$Links = @( 'left4dead2', 'left4dead2_dlc1', 'left4dead2_dlc2', 'left4dead2_dlc3', 'update', 'hl2', 'platform' )

if ( ! ( Test-Path -LiteralPath $Game -PathType Container ) )
{
	New-Item -ItemType Directory -Path $Game | Out-Null
}

foreach ( $name in $Links )
{
	$link = Join-Path $Game $name
	$target = Join-Path $Retail $name
	if ( ! ( Test-Path -LiteralPath $target -PathType Container ) )
	{
		throw "retail directory missing: $target"
	}

	# Get-Item reports the junction itself, unlike Test-Path, which resolves it.
	$item = Get-Item -LiteralPath $link -Force -ErrorAction SilentlyContinue
	if ( ! $item )
	{
		New-Item -ItemType Junction -Path $link -Target $target | Out-Null
		"linked $name"
		continue
	}
	if ( $item.LinkType -ne 'Junction' )
	{
		throw "$link exists and is not a junction"
	}
	$current = @( $item.Target )[0]
	if ( ! $current -or ( $current.TrimEnd( '\' ) -ne $target.TrimEnd( '\' ) ) )
	{
		throw "$link points at $current, expected $target"
	}
}

$appId = Join-Path $Game 'steam_appid.txt'
$appIdText = "550`n"
if ( ! ( Test-Path -LiteralPath $appId -PathType Leaf ) -or ( [IO.File]::ReadAllText( $appId ) -ne $appIdText ) )
{
	[IO.File]::WriteAllText( $appId, $appIdText )
	"wrote steam_appid.txt"
}

& ( Join-Path $PSScriptRoot 'setup_physics.ps1' )
