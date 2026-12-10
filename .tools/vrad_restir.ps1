# Bakes enhanced lighting (<map>.light) for a Left 4 Dead 2 map with vrad_restir.
#
#	.tools/vrad_restir.ps1 [-fast|-final|-restir_preview] [vrad_restir options] <map | map.bsp>
#
# The map is read from game/left4slop2/maps, from a retail layer's maps folder, or from an extracted copy under
# .tmp/vrad_restir/maps; the .light lands in game/left4slop2/maps unless -restir_lightdir says otherwise. Ship
# -restir_preview to iterate on light classes in minutes and -final for a shipping bake.
#
# The tool's file system does not understand the |appid_550| mounts of game/left4slop2/gameinfo.txt, so its search
# paths are rewritten as loose retail paths into a private gameinfo under .tmp/vrad_restir. The map itself is a file
# the tool opens directly (the baker reopens it for its lump identities), so a map packed in a VPK has to be
# extracted under .tmp/vrad_restir/maps first.
#
#	L4D2_ROOT=<retail or extracted Left 4 Dead 2 folder> overrides the install found by vrad_restir_steamapp.ps1.

$ErrorActionPreference = 'Stop'

$Repo = Split-Path -Parent $PSScriptRoot
$Game = Join-Path $Repo 'game'
$Mod = Join-Path $Game 'left4slop2'
$Scratch = Join-Path $Repo '.tmp\vrad_restir'
$ToolDir = Join-Path $Game 'bin\x64'
$Tool = Join-Path $ToolDir 'vrad_restir.exe'
$LightDir = Join-Path $Mod 'maps'

if ( ! ( Test-Path -LiteralPath $Tool -PathType Leaf ) )
{
	Write-Host "vrad_restir.exe not found in $ToolDir - build the vrad_restir projects first."
	exit 1
}

$L4D2Root = $env:L4D2_ROOT
if ( ! $L4D2Root )
{
	$L4D2Root = & ( Join-Path $PSScriptRoot 'vrad_restir_steamapp.ps1' ) 'Left 4 Dead 2'
}
if ( ! $L4D2Root -or ! ( Test-Path -LiteralPath ( Join-Path $L4D2Root 'left4dead2\pak01_dir.vpk' ) ) )
{
	Write-Host 'Left 4 Dead 2 content not found - set L4D2_ROOT to a retail or extracted install.'
	exit 1
}

# The last argument is the map; everything before it is passed through.
if ( $args.Count -eq 0 )
{
	Write-Host 'usage: vrad_restir.bat [-fast|-final|-restir_preview] [vrad_restir options] <map | map.bsp>'
	exit 1
}
$map = "$($args[-1])"
$options = @()
if ( $args.Count -gt 1 )
{
	$options = @( $args[0..( $args.Count - 2 )] )
}

# A map name resolves under the mod's maps, then the retail layers in mount order, then an extracted copy.
$layers = @( 'update', 'left4dead2_dlc3', 'left4dead2_dlc2', 'left4dead2_dlc1', 'left4dead2' )
$mapPath = $null
foreach ( $candidate in @(
		$map,
		( Join-Path $Mod "maps\$map" ),
		( Join-Path $Mod "maps\$map.bsp" ) ) )
{
	if ( Test-Path -LiteralPath $candidate -PathType Leaf )
	{
		$mapPath = ( Resolve-Path -LiteralPath $candidate ).ProviderPath
		break
	}
}
if ( ! $mapPath )
{
	foreach ( $layer in $layers )
	{
		foreach ( $suffix in @( '', '.bsp' ) )
		{
			$candidate = Join-Path $L4D2Root "$layer\maps\$map$suffix"
			if ( Test-Path -LiteralPath $candidate -PathType Leaf )
			{
				$mapPath = ( Resolve-Path -LiteralPath $candidate ).ProviderPath
				break
			}
		}
		if ( $mapPath ) { break }
	}
}
if ( ! $mapPath )
{
	foreach ( $suffix in @( '', '.bsp' ) )
	{
		$candidate = Join-Path $Scratch "maps\$map$suffix"
		if ( Test-Path -LiteralPath $candidate -PathType Leaf )
		{
			$mapPath = ( Resolve-Path -LiteralPath $candidate ).ProviderPath
			break
		}
	}
}
if ( ! $mapPath )
{
	Write-Host "map not found: $map"
	exit 1
}

# Private gameinfo: the mod's own search paths with the retail mounts expanded to loose paths. The map's own
# materials and models come from the retail layers exactly as the game mounts them.
$toolGame = Join-Path $Scratch 'gameinfo'
New-Item -ItemType Directory -Path $toolGame -Force | Out-Null
$searchPaths = [Collections.Generic.List[string]]::new()
# An extracted add-on mounts ahead of the game content, the way the game mounts add-ons.
if ( $env:L4D2_ADDON_PATH -and ( Test-Path -LiteralPath $env:L4D2_ADDON_PATH ) )
{
	$searchPaths.Add( "`t`t`tgame`t`"$env:L4D2_ADDON_PATH`"" )
}
$gameInfoPath = Join-Path $Mod 'gameinfo.txt'
if ( ! ( Test-Path -LiteralPath $gameInfoPath ) )
{
	Write-Host "missing $gameInfoPath"
	exit 1
}
foreach ( $line in [IO.File]::ReadAllLines( $gameInfoPath ) )
{
	$match = [regex]::Match( $line, '^\s*(Game|Platform)\s+"?([^"\s]+)"?' )
	if ( ! $match.Success ) { continue }
	$kind = $match.Groups[1].Value
	$raw = $match.Groups[2].Value
	if ( $raw.StartsWith( '|gameinfo_path|' ) ) { $path = Join-Path $Mod $raw.Substring( 15 ) }
	elseif ( $raw.StartsWith( '|appid_550|' ) ) { $path = Join-Path $L4D2Root $raw.Substring( 11 ) }
	else { $path = $raw }
	if ( ! ( Test-Path -LiteralPath $path ) ) { continue }
	$path = ( Resolve-Path -LiteralPath $path ).ProviderPath
	$searchPaths.Add( "`t`t`t$($kind.ToLower())`t`"$path`"" )
}
if ( $searchPaths.Count -eq 0 )
{
	Write-Host "no usable search paths in $gameInfoPath"
	exit 1
}
$gameInfo = @(
	'"GameInfo"',
	'{',
	'	game	"VRAD ReSTIR tool mount"',
	'	type multiplayer_only',
	'	FileSystem',
	'	{',
	'		SteamAppId 550',
	'		SearchPaths',
	'		{'
) + $searchPaths + @( '		}', '	}', '}' )
[IO.File]::WriteAllText( ( Join-Path $toolGame 'gameinfo.txt' ), ( $gameInfo -join "`n" ) + "`n" )

# Defaults apply to every option not given. A preset (-fast/-final/-restir_preview) replaces the quality knobs, and
# -restir_preview also drops the bounce settings the tool does not use for it.
$used = @( $options )
if ( $used -notcontains '-restir_shadowmaps' ) { $used += '-restir_shadowmaps' }
if ( $used -notcontains '-restir_skyibl' ) { $used += '-restir_skyibl' }
if ( $used -notcontains '-restir_ambientgrid' ) { $used += @( '-restir_ambientgrid', '28' ) }
if ( $used -notcontains '-restir_lightdir' ) { $used += @( '-restir_lightdir', $LightDir ) }
$preset = ( $used -contains '-fast' ) -or ( $used -contains '-final' )
$preview = $used -contains '-restir_preview'
if ( ! $preset -and ! $preview )
{
	if ( $used -notcontains '-restir_iterations' ) { $used += @( '-restir_iterations', '1024' ) }
	if ( $used -notcontains '-restir_candidates' ) { $used += @( '-restir_candidates', '32' ) }
	if ( $used -notcontains '-restir_maxbounces' ) { $used += @( '-restir_maxbounces', '8' ) }
	if ( $used -notcontains '-restir_hlight_density' ) { $used += @( '-restir_hlight_density', '2' ) }
}

$lightDir = $LightDir
$at = [Array]::IndexOf( $used, '-restir_lightdir' )
if ( $at -ge 0 -and $at + 1 -lt $used.Count ) { $lightDir = $used[$at + 1] }
New-Item -ItemType Directory -Path $lightDir -Force | Out-Null

Write-Host ( 'Options:' + ( $used -join ' ' ) )
& $Tool @used '-game' $toolGame $mapPath
exit $LASTEXITCODE
