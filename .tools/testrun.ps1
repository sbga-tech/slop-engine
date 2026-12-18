# Runs the game or a dedicated server from a fixed folder (.tmp/testrun/<Slot>), so Windows Firewall sees the same
# program path on every test run and asks once per slot instead of once per scratch copy.
#
#	.tools/testrun.ps1 -Agent 6796 -Task smoke -Map c1m2_streets -Script .tmp\smoke\check.vtest
#	.tools/testrun.ps1 -Agent sound -Task intro -Overlay .wt\snd\game -Map c1m1_hotel -Script .tmp\snd\intro.vtest
#	.tools/testrun.ps1 -Agent sound -Task lan -Server -Slot server -LockHeld -Map c1m1_hotel -Script .tmp\snd\srv.vtest
#	.tools/testrun.ps1 -Agent sound -Task lan -LockHeld -Script .tmp\snd\cl.vtest -ExtraArgs "+connect 127.0.0.1:27115"
#
# Without -Map the client starts no local server (connect through -ExtraArgs); the dedicated server needs -Map.
#
# Before each run the slot mirrors -Source (default game/): workshop add-ons, screenshots, PSO caches, PDBs, logs and
# the user's config.cfg/video.txt are left out. Each -Overlay folder is then copied over it with its relative layout
# (bin\x64\x.dll, left4slop2\bin\x64\y.dll, left4slop2\addons\z.vpk). Outputs (console.log, screenshots) are copied
# to .tmp/testrun/out/<Agent>-<Task>-<time>.
#
# The run takes .tmp/gpu.lock unless -LockHeld says the caller already holds it (paired client and server runs), and
# refuses to start while a client from another folder runs: the game allows one client per machine.

param(
	[Parameter( Mandatory = $true )] [string] $Agent,
	[Parameter( Mandatory = $true )] [string] $Task,
	[string] $Map = '',
	[Parameter( Mandatory = $true )] [string] $Script,
	[string] $Source = 'game',
	[string[]] $Overlay = @(),
	[ValidatePattern( '^[a-z0-9]+$' )] [string] $Slot = 'game',
	[switch] $Server,
	[switch] $LockHeld,
	[string] $ExtraArgs = '',
	[int] $Width = 1280,
	[int] $Height = 720,
	[int] $TimeoutSec = 600,
	[int] $LockWaitSec = 1800
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$root = Join-Path $repo '.tmp\testrun'
$dir = Join-Path $root $Slot
$mod = Join-Path $dir 'left4slop2'
$lock = Join-Path $repo '.tmp\gpu.lock'
$src = ( Resolve-Path $Source ).Path

if ( !$Server )
{
	$other = Get-Process left4slop2_win64 -ErrorAction SilentlyContinue | Where-Object { $_.Path -and !$_.Path.StartsWith( $dir, 'OrdinalIgnoreCase' ) }
	if ( $other ) { throw "A game client is already running ($( $other[0].Path )); only one client can run at a time." }
}

$held = $null
if ( !$LockHeld )
{
	$deadline = ( Get-Date ).AddSeconds( $LockWaitSec )
	while ( !$held )
	{
		try { $held = [IO.File]::Open( $lock, 'CreateNew', 'Write' ) }
		catch [IO.IOException]
		{
			if ( ( Get-Date ) -gt $deadline ) { throw "gpu.lock still held after $LockWaitSec s: $( Get-Content $lock -ErrorAction SilentlyContinue )" }
			Start-Sleep -Seconds 5
		}
	}
	$writer = [IO.StreamWriter]::new( $held )
	$writer.Write( "$Agent $Task $( Get-Date -Format s ) pid $PID testrun $Slot" )
	$writer.Close()
}

try
{
	robocopy $src $dir /MIR /XD ( Join-Path $src 'left4slop2\addons\workshop' ) ( Join-Path $src 'left4slop2\screenshots' ) ( Join-Path $src 'left4slop2\pso' ) /XF *.pdb console.log config.cfg video.txt /NFL /NDL /NJH /NJS /NP | Out-Null
	if ( $LASTEXITCODE -ge 8 ) { throw "robocopy $src failed ($LASTEXITCODE)" }
	foreach ( $ov in $Overlay )
	{
		robocopy ( Resolve-Path $ov ).Path $dir /E /XF *.pdb /NFL /NDL /NJH /NJS /NP | Out-Null
		if ( $LASTEXITCODE -ge 8 ) { throw "robocopy overlay $ov failed ($LASTEXITCODE)" }
	}
	# Excluded from the mirror, so a previous run's state would otherwise survive in the slot.
	Remove-Item ( Join-Path $mod 'cfg\config.cfg' ), ( Join-Path $mod 'cfg\video.txt' ), ( Join-Path $mod 'console.log' ) -ErrorAction SilentlyContinue
	Remove-Item ( Join-Path $mod 'screenshots' ) -Recurse -Force -ErrorAction SilentlyContinue

	$name = [IO.Path]::GetFileNameWithoutExtension( $Script )
	New-Item -ItemType Directory ( Join-Path $mod 'testscripts' ) -Force | Out-Null
	Copy-Item $Script ( Join-Path $mod "testscripts\$name.vtest" ) -Force

	$started = Get-Date
	if ( $Server )
	{
		$exe = Join-Path $dir 'srcds_x64.exe'
		if ( !$Map ) { throw '-Server needs -Map' }
		$arguments = "-console -game left4slop2 -insecure +sv_lan 1 +sv_cheats 1 -nomessagebox -condebug +map $Map +Test_StartScript $name $ExtraArgs"
		$p = Start-Process $exe -WorkingDirectory $dir -ArgumentList $arguments -PassThru -WindowStyle Minimized
	}
	else
	{
		$exe = Join-Path $dir 'left4slop2_win64.exe'
		$mapArg = if ( $Map ) { "+map $Map " } else { '' }
		$arguments = "-game left4slop2 -insecure -novid -nojoy -windowed -w $Width -h $Height -nomessagebox -condebug -conclearlog +sv_lan 1 +sv_cheats 1 $mapArg+Test_StartScript $name $ExtraArgs"
		$p = Start-Process $exe -WorkingDirectory $dir -ArgumentList $arguments -PassThru
	}
	# The client can hand off to a relaunched copy of itself (exit 0 at once), so wait for every game process
	# running from this slot, not just the one started here.
	$deadline = $started.AddSeconds( $TimeoutSec )
	$timedOut = $false
	do
	{
		do
		{
			$running = @( $p ) + @( Get-Process left4slop2_win64, srcds_x64 -ErrorAction SilentlyContinue |
				Where-Object { $_.Path -and $_.Path.StartsWith( $dir, 'OrdinalIgnoreCase' ) } )
			$running = @( $running | Where-Object { !$_.HasExited } )
			foreach ( $r in $running )
			{
				$left = [Math]::Max( 0, [int]( $deadline - ( Get-Date ) ).TotalMilliseconds )
				if ( !$r.WaitForExit( $left ) ) { $timedOut = $true }
			}
		} while ( $running.Count -and !$timedOut )
		if ( $timedOut ) { break }
		# A relaunch can start a moment after the first process exits.
		Start-Sleep -Seconds 3
		$late = @( Get-Process left4slop2_win64, srcds_x64 -ErrorAction SilentlyContinue |
			Where-Object { $_.Path -and $_.Path.StartsWith( $dir, 'OrdinalIgnoreCase' ) } )
	} while ( $late.Count )
	if ( $timedOut )
	{
		Get-Process left4slop2_win64, srcds_x64 -ErrorAction SilentlyContinue |
			Where-Object { $_.Path -and $_.Path.StartsWith( $dir, 'OrdinalIgnoreCase' ) } | Stop-Process -Force
		Write-Output "TIMEOUT after $TimeoutSec s"
	}

	$out = Join-Path $root ( 'out\{0}-{1}-{2}' -f $Agent, $Task, ( Get-Date -Format 'yyyyMMdd-HHmmss' ) )
	New-Item -ItemType Directory $out -Force | Out-Null
	Copy-Item ( Join-Path $mod 'console.log' ) $out -ErrorAction SilentlyContinue
	if ( Test-Path ( Join-Path $mod 'screenshots' ) ) { Copy-Item ( Join-Path $mod 'screenshots\*' ) $out }
	$dumps = Get-ChildItem 'F:\Steam\dumps' -Filter *.dmp -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $started }
	Write-Output "exit $( $p.ExitCode )"
	Write-Output "out $out"
	foreach ( $d in $dumps ) { Write-Output "dump $( $d.FullName )" }
	exit $p.ExitCode
}
finally
{
	if ( $held ) { Remove-Item $lock -Force }
}
