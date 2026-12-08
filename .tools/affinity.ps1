# Runs a command line pinned to the last four logical cores, so compiles never take the whole CPU. Child processes
# (MSBuild nodes, cl.exe, link.exe, ShaderCompiler3, dxc) inherit the affinity. Pass /nr:false to MSBuild so it never
# reuses an older, unpinned node.
#
#	.tools/affinity.ps1 -Cmd "MSBuild.exe l4d2.sln -t:studiorender_win64 -p:Configuration=Release -p:Platform=win64 -m:4 /nr:false"
#	.tools/affinity.ps1 -Cmd "cl.exe @base.rsp @src0.rsp"
#	.tools/affinity.ps1 -Cmd "src\devtools\bin\x64\ShaderCompiler3.exe -stage .tmp\stage"
#
# The whole command line is one string, run through cmd.exe. Do not pass the command as separate tokens: PowerShell's
# -File parser splits `-t:foo` into `-t` and `foo`, which silently breaks MSBuild switches.

param(
	[Parameter( Mandatory = $true )]
	[string] $Cmd
)

$ErrorActionPreference = 'Stop'

$cores = [Environment]::ProcessorCount
$count = [Math]::Min( 4, $cores )
$mask = [int64]( ( 1 -shl $count ) - 1 ) -shl ( $cores - $count )

# Pin this shell first: every process it starts afterwards inherits the mask.
$self = [Diagnostics.Process]::GetCurrentProcess()
$self.ProcessorAffinity = [IntPtr]$mask

& cmd.exe /d /s /c $Cmd
exit $LASTEXITCODE
