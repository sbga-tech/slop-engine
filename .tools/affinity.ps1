# Runs a command pinned to the last four logical cores, so compiles never take the whole CPU. Child processes
# (MSBuild nodes, cl.exe, link.exe) inherit the affinity. Pass /nr:false to MSBuild so it never reuses an older,
# unpinned node.
#
#	.tools/affinity.ps1 MSBuild.exe l4d2.sln -p:Configuration=Release -p:Platform=win64 -m:4 /nr:false
#	.tools/affinity.ps1 cl.exe @base.rsp @src0.rsp

# No param block: every token after the command, including ones that look like PowerShell switches (-p:..., -m:4),
# is passed through untouched.
if ( $args.Count -lt 1 )
{
	throw 'usage: affinity.ps1 <command> [arguments...]'
}
$command = $args[0]
$arguments = @( $args | Select-Object -Skip 1 )

$ErrorActionPreference = 'Stop'

$cores = [Environment]::ProcessorCount
$count = [Math]::Min( 4, $cores )
$mask = [int64]( ( 1 -shl $count ) - 1 ) -shl ( $cores - $count )

# Start suspended is not available here, so pin this shell first: a child created afterwards inherits it.
$self = [Diagnostics.Process]::GetCurrentProcess()
$self.ProcessorAffinity = [IntPtr]$mask

& $command @arguments
exit $LASTEXITCODE
