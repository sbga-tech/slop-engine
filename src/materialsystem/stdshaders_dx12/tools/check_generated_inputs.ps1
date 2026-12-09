# Fails the stdshader_dx12 build when generated\ was produced from other shader sources. generated\ is never
# committed and the DLL compiles it directly, so a stale copy binds the DLL to the combo ABI of an older publish;
# the build stops here and names the command that refreshes it instead of failing inside the compiler.
# ShaderCompiler3 writes generated\inputs.sha256 (InputsDigest in utils\shadercompiler3\shadercompiler3.cpp); this
# recomputes the same digest from the sources, so it compares content and a fresh checkout still matches.
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$stamp = Join-Path $root 'generated\inputs.sha256'
if ( -not ( Test-Path $stamp ) )
{
	[Console]::Error.WriteLine( 'stdshader_dx12: generated\ is missing or predates its inputs stamp. Run src\devtools\bin\buildshaders_dx12.bat -stage <dir> before building.' )
	exit 1
}

$sha = [System.Security.Cryptography.SHA256]::Create()
function Get-Hex( [byte[]] $bytes ) { -join ( $bytes | ForEach-Object { $_.ToString( 'x2' ) } ) }

$lines = [System.Collections.Generic.List[string]]::new()
foreach ( $dir in 'manifests', 'hlsl', 'native_src', 'legacy_reference' )
{
	$path = Join-Path $root $dir
	if ( -not ( Test-Path $path ) ) { continue }
	foreach ( $file in Get-ChildItem -Path $path -Recurse -File )
	{
		$relative = $file.FullName.Substring( $root.Length + 1 ).Replace( '\', '/' )
		$lines.Add( $relative + "`t" + ( Get-Hex $sha.ComputeHash( [System.IO.File]::ReadAllBytes( $file.FullName ) ) ) + "`n" )
	}
}
$sorted = $lines.ToArray()
[Array]::Sort( $sorted, [StringComparer]::Ordinal )
$digest = Get-Hex $sha.ComputeHash( [System.Text.Encoding]::UTF8.GetBytes( -join $sorted ) )

if ( $digest -ne ( Get-Content -Raw $stamp ).Trim() )
{
	[Console]::Error.WriteLine( 'stdshader_dx12: generated\ was built from other shader sources. Run src\devtools\bin\buildshaders_dx12.bat -stage <dir> and rebuild.' )
	exit 1
}
