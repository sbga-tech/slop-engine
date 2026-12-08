# Fails the stdshader_dx12 build when generated\ was produced from older shader sources. generated\ is never
# committed and the DLL compiles it directly, so a stale copy binds the DLL to the combo ABI of an older publish;
# the build stops here and names the command that refreshes it instead of failing inside the compiler.
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$report = Join-Path $root 'generated\report.txt'
if ( -not ( Test-Path $report ) )
{
	[Console]::Error.WriteLine( 'stdshader_dx12: generated\ is missing. Run src\devtools\bin\buildshaders_dx12.bat -stage <dir> before building.' )
	exit 1
}

$built = ( Get-Item $report ).LastWriteTimeUtc
$newest = Get-ChildItem -Path ( Join-Path $root 'manifests' ), ( Join-Path $root 'hlsl' ), ( Join-Path $root 'native_src' ), ( Join-Path $root 'legacy_reference' ) -Recurse -File |
	Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
if ( $newest.LastWriteTimeUtc -gt $built )
{
	[Console]::Error.WriteLine( "stdshader_dx12: generated\ is older than $($newest.FullName). Run src\devtools\bin\buildshaders_dx12.bat -stage <dir> and rebuild." )
	exit 1
}
