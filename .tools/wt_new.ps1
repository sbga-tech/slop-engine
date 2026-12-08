# Adds .wt/<task> from master (or -Base <branch>) and fills it with the prebuilt binaries and build inputs git
# ignores: src/devtools (vpc, protoc, the perl that vscript's build step runs, the shader compiler), src/lib
# (libraries the tree builds itself, e.g. cryptlib, libz), src/thirdparty (dxc, dxbcSigner) and
# src/materialsystem/stdshaders_dx12/generated (ShaderCompiler3 output the renderer compiles against). A fresh
# worktree has none of them, so it can neither generate projects nor build. Re-running on an existing worktree only
# refreshes them.
# -Remove drops the worktree with its build output, its branch and .tmp/<task>. Run it only once the work is
# squash-merged or abandoned: squash merges leave the branch unmerged in git's eyes, so it is deleted regardless.
#
#	.tools/wt_new.ps1 mytask
#	.tools/wt_new.ps1 mytask -Base Stage3Import
#	.tools/wt_new.ps1 mytask -Remove
#
# Run it from the main checkout or from any worktree: worktrees, binaries and temp files all belong to
# the main checkout.

param(
	[Parameter( Position = 0, Mandatory = $true )]
	[string] $Task,

	[switch] $Remove,

	[string] $Base = 'master'
)

$ErrorActionPreference = 'Stop'

$Repo = Split-Path -Parent $PSScriptRoot

function Invoke-Git
{
	param( [string[]] $Arguments )

	$output = & git -C $Repo @Arguments
	if ( $LASTEXITCODE -ne 0 )
	{
		throw "git $($Arguments -join ' ') failed"
	}

	return $output
}

# git prints paths with forward slashes, so compare in that form, case-insensitively like NTFS.
function Convert-ToGitPath( [string] $Path )
{
	return ( [IO.Path]::GetFullPath( $Path ) -replace '\\', '/' ).TrimEnd( '/' ).ToLowerInvariant()
}

# git lists the main working tree first; worktrees are named relative to it.
function Get-Worktrees
{
	$paths = @()
	foreach ( $line in Invoke-Git @( 'worktree', 'list', '--porcelain' ) )
	{
		if ( $line -like 'worktree *' )
		{
			$paths += $line.Substring( 9 ).Trim()
		}
	}
	if ( $paths.Count -eq 0 )
	{
		throw "git reports no working tree in $Repo"
	}

	return $paths
}

# Copies every file of the input directories above that git ignores, by relative path, so tools, libraries and
# generated inputs added there later come along without teaching this script about them.
function Copy-IgnoredBinaries
{
	param( [string] $MainRoot, [string] $WorktreeRoot )

	# Only the main checkout has them: they are never committed, so a worktree never lists any.
	$inputs = @( 'src/devtools', 'src/lib', 'src/thirdparty', 'src/materialsystem/stdshaders_dx12/generated' )
	$files = @( & git -C $MainRoot ls-files --others --ignored --exclude-standard -- $inputs )
	if ( $LASTEXITCODE -ne 0 )
	{
		throw 'git ls-files failed'
	}
	if ( $files.Count -eq 0 )
	{
		throw "no ignored files in $( Join-Path $MainRoot 'src/devtools/bin' ); build vpc there first"
	}

	foreach ( $file in $files )
	{
		$target = Join-Path $WorktreeRoot $file.Replace( '/', '\' )
		$directory = Split-Path -Parent $target
		if ( ! ( Test-Path -LiteralPath $directory ) )
		{
			New-Item -ItemType Directory -Path $directory | Out-Null
		}
		Copy-Item -LiteralPath ( Join-Path $MainRoot $file.Replace( '/', '\' ) ) -Destination $target -Force
	}

	"copied $($files.Count) ignored binaries"
}

$worktrees = @( Get-Worktrees )
$mainRoot = $worktrees[0]
$worktreePath = Join-Path $mainRoot ".wt\$Task"
$tmpPath = Join-Path $mainRoot ".tmp\$Task"
$registered = @(
	$worktrees | Where-Object { ( Convert-ToGitPath $_ ) -eq ( Convert-ToGitPath $worktreePath ) }
).Count -gt 0

if ( $Remove )
{
	if ( $registered )
	{
		# git neither deletes directory junctions nor the directory holding them, so drop the links to
		# the retail install first. Only the link goes; the target is never touched.
		$gamePath = Join-Path $worktreePath 'game'
		if ( Test-Path -LiteralPath $gamePath -PathType Container )
		{
			foreach ( $item in Get-ChildItem -LiteralPath $gamePath -Force -Directory )
			{
				if ( $item.LinkType -eq 'Junction' )
				{
					[IO.Directory]::Delete( $item.FullName )
				}
			}
		}

		# --force: build output and setup files are untracked by design.
		Invoke-Git @( 'worktree', 'remove', '--force', $worktreePath ) | Out-Null
		if ( Test-Path -LiteralPath $worktreePath )
		{
			throw "git removed $worktreePath from its list but left files behind"
		}
		"removed worktree $worktreePath"
	}
	elseif ( Test-Path -LiteralPath $worktreePath )
	{
		throw "$worktreePath exists but is not a registered worktree"
	}

	if ( @( Invoke-Git @( 'branch', '--list', $Task ) ).Count -gt 0 )
	{
		Invoke-Git @( 'branch', '-D', $Task ) | Out-Null
		"deleted branch $Task"
	}

	if ( Test-Path -LiteralPath $tmpPath )
	{
		Remove-Item -LiteralPath $tmpPath -Recurse -Force
		"removed $tmpPath"
	}

	return
}

if ( $registered )
{
	"worktree exists: $worktreePath"
}
elseif ( @( Invoke-Git @( 'branch', '--list', $Task ) ).Count -gt 0 )
{
	Invoke-Git @( 'worktree', 'add', $worktreePath, $Task ) | Out-Null
	"created worktree $worktreePath"
}
else
{
	Invoke-Git @( 'worktree', 'add', $worktreePath, '-b', $Task, $Base ) | Out-Null
	"created worktree $worktreePath from $Base"
}

Copy-IgnoredBinaries $mainRoot $worktreePath
