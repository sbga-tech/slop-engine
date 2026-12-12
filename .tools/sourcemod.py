# Export this build's SDK, clone the local GPL fork and stage the Windows x64 runtime outside src/.
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile

import sm_gamedata
import sm_plugins

ROOT = Path(__file__).resolve().parents[1]
WORKSPACE = ROOT.parents[1] if ROOT.parent.name == '.wt' else ROOT
FORK = WORKSPACE.parent / 'sourcemod-left4slop2'
REVISION = '6296c5145e056fec6f6c5faa61e8c18ec34b7f75'
# The local import contains these exact codeload snapshots (AMTL also under SourcePawn).
# Only AMBuild needs downloading at build time. SP 1.12 vm/AMBuilder selects interpreter on x86_64.
ARCHIVES = {
	'hl2sdk-manifests': ('931f7aa57823c3bcf34f1867e28d8d12769a8ba7',
		'e7187ba13e0d20b668b74f2971143e9e96e98f1cd70c6c76695c6f7aff1b64d6'),
	'amtl': ('2d3b1a3378a3728637f26660c9ffc2df3189cf62',
		'c952f201a010eb285d3c5d4c195d24292f7e07ca6574c57ea30db01469a6b5dc'),
	'safetyhook': ('8c6692c85a6c41f5d89f744da57b5ba43515b4ec',
		'1762ff74780780e1c9c7ac981d61fe1346c2c726c33f307849c5d96350e946ae'),
	'sourcepawn': ('11b22edb634b9764d19fd28699e03289cfd18520',
		'2c0fadfcf7ce36b4313357ca61cb065094cf1a250993e0333d7fca42098d7f93'),
	'sourcemod': ('334baf647fea57a94a5619083124704227074f70',
		'26af564fcb28c6f7e6bd81795595a74c48ea970096f4c353f1005aed52494c06'),
	'ambuild': ('5b0aa725beef33c9cf6a1b00659a010c3d9120d3',
		'18781e444b89fbbec60df19be149aa7c151dfb06a6aeb5980d066e4998fa7c4f'),
}


def run(*args, **kw):
	subprocess.run(args, check=True, **kw)


def fetch(name, cache):
	ref, expected = ARCHIVES[name]
	path = cache / (name + '.tar.gz')
	if not path.exists():
		partial = path.with_suffix('.part')
		run('curl.exe', '-fsSL', '--retry', '20', '--retry-all-errors', '-o', partial,
			f'https://codeload.github.com/alliedmodders/{name}/tar.gz/{ref}')
		partial.replace(path)
	if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
		raise ValueError(f'Wrong SHA-256: {path}')
	return path


def export_sdk(dest):
	src = ROOT / 'src'
	for source, target in [('public', 'public'), ('common', 'common'),
		('thirdparty/protobuf-2.5.0/src/google', 'common/google'),
		('thirdparty/telemetry/include', 'thirdparty/telemetry/include'),
		('thirdparty/JSON_parser', 'thirdparty/JSON_parser')]:
		for header in (src / source).rglob('*.h'):
			out = dest / target / header.relative_to(src / source)
			out.parent.mkdir(parents=True, exist_ok=True)
			shutil.copyfile(header, out)
	(dest / 'lib').mkdir()
	for library in ('tier0', 'tier1', 'mathlib', 'vstdlib'):
		shutil.copy2(src / 'lib/public/x64' / (library + '.lib'), dest / 'lib')


def stage_plugins(obj, plugins, probe):
	for binary in (obj / 'plugins').glob('*.smx'):
		shutil.copy2(binary, plugins)
	# Stock nextmap explicitly rejects L4D2; keep it available but out of autoload.
	nextmap = plugins / 'nextmap.smx'
	if nextmap.exists():
		disabled = plugins / 'disabled'
		disabled.mkdir(exist_ok=True)
		nextmap.replace(disabled / nextmap.name)
	for name in ('stage5.smx', 'extensions.smx', 'gamedata.smx', 'namedhooks.smx'):
		target = plugins / name
		if probe:
			shutil.copy2(obj / 'probe' / name, target)
		elif target.exists():
			# Retire probes from older installs without deleting any plugin binaries.
			disabled = plugins / 'disabled'
			disabled.mkdir(exist_ok=True)
			target.replace(disabled / name)


def stage(fork, obj, game, probe=False):
	mod = game / 'left4slop2'
	addon = mod / 'addons/sourcemod'
	bin_dir = addon / 'bin/x64'
	for directory in (bin_dir, addon / 'plugins', addon / 'extensions/x64', addon / 'logs', addon / 'data'):
		directory.mkdir(parents=True, exist_ok=True)
	for name in ('sourcemod.left4slop2.dll', 'sourcemod.logic.dll'):
		shutil.copy2(obj / name, bin_dir)
	shutil.copy2(obj / 'sourcepawn/libsourcepawn/windows-x86_64/libsourcepawn.dll', bin_dir / 'sourcepawn.vm.dll')
	stage_plugins(obj, addon / 'plugins', probe)
	shutil.copy2(obj / 'left4dhooks.smx', addon / 'plugins')
	shutil.copy2(obj / 'left4dhooks.l4d2.cfg', addon / 'data')
	for binary in obj.glob('*.ext.dll'):
		shutil.copy2(binary, addon / 'extensions/x64')
	for marker in obj.glob('*.autoload'):
		shutil.copy2(marker, addon / 'extensions')
	for name in ('gamedata', 'translations', 'licenses'):
		shutil.copytree(fork / name, addon / name, dirs_exist_ok=True)
	# Campaign installs have no mapcycle. Seed the engine's default from the mounted BSPs;
	# Existing server cycles take priority.
	cycle = mod / 'cfg/mapcycle.txt'
	if not cycle.exists() and not (mod / 'mapcycle.txt').exists():
		retail = Path(os.environ['ProgramFiles(x86)']) / 'Steam/steamapps/common/Left 4 Dead 2'
		maps = {file.stem for folder in [mod, *retail.glob('left4dead2*')] for file in (folder / 'maps').glob('*.bsp')}
		if maps:
			cycle.parent.mkdir(parents=True, exist_ok=True)
			cycle.write_text(''.join(name + '\n' for name in sorted(maps)), encoding='utf-8')
	# Replace retail masters with the build-specific ones; keep the stock custom override paths.
	shutil.copytree(obj / 'windows64', addon / 'gamedata', dirs_exist_ok=True)
	# Seed, never replace local server policy. This target has neither MMS nor automatic updates.
	for file in (fork / 'configs').rglob('*'):
		rel = file.relative_to(fork / 'configs')
		if not file.is_file() or rel.parts[0] == 'metamod':
			continue
		target = mod / 'cfg/sourcemod' / file.name if rel.parts[0] == 'cfg' else addon / 'configs' / rel
		if not target.exists():
			target.parent.mkdir(parents=True, exist_ok=True)
			shutil.copy2(file, target)


def build_hooks(fork, build, probe):
	with tarfile.open(sm_gamedata.hooks_archive()) as archive:
		archive.extractall(build, filter='data')
	source = build / ('Left4DHooks-' + sm_gamedata.REF) / 'sourcemod'
	shutil.copy2(source / 'data/left4dhooks.l4d2.cfg', build)
	compiler = build / 'sourcepawn/spcomp/windows-x86_64/spcomp.exe'
	for script in [source / 'scripting/left4dhooks.sp'] + ([fork / 'left4slop2/namedhooks.sp'] if probe else []):
		target = (build / 'probe' if script.stem == 'namedhooks' else build) / (script.stem + '.smx')
		cmd = (f'"{compiler}" -i"{fork}/plugins/include" -i"{source}/scripting/include" '
			f'-o"{target}" "{script}"')
		run('powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ROOT / '.tools/affinity.ps1',
			'-Cmd', cmd, cwd=build)


def main():
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--game', type=Path, help='stage under this game root (default: temporary build/package)')
	parser.add_argument('--verify-upstream', action='store_true', help='also fetch and hash the original snapshots')
	parser.add_argument('--fork', type=Path, default=FORK, help='local fork or worktree')
	parser.add_argument('--ref', help='commit or branch to build from that fork')
	parser.add_argument('--probe', action='store_true', help='also build and stage core, extension and SDKCall probes')
	plugins = parser.add_mutually_exclusive_group()
	plugins.add_argument('--plugins', choices=['common'], help='compile and install the pinned common plugin set')
	plugins.add_argument('--zonemod', action='store_true', help='build and stage the pinned competitive match mode')
	args = parser.parse_args()
	cache = WORKSPACE / '.tmp' / (ROOT.name if ROOT != WORKSPACE else 'Stage5SmCore')
	cache.mkdir(parents=True, exist_ok=True)
	if args.zonemod:
		sm_gamedata.CACHE = cache / 'cache'
	if args.verify_upstream:
		for name in ARCHIVES:
			fetch(name, cache)
	build = Path(tempfile.mkdtemp(dir=cache, prefix='sm-'))
	print(f'Building in {build}', flush=True)
	fork = build / 'fork'
	run('git', 'clone', '--local', '--no-checkout', args.fork, fork)
	ref = args.ref or ('HEAD' if args.fork != FORK else REVISION)
	commit = subprocess.check_output(['git', '-C', args.fork, 'rev-parse', ref], text=True).strip()
	run('git', '-C', fork, '-c', 'core.autocrlf=false', 'checkout', '--detach', commit)
	sm_gamedata.generate(args.game or ROOT / 'game', fork, build / 'windows64', zonemod=args.zonemod)
	export_sdk(build / 'sdk')
	with tarfile.open(fetch('ambuild', cache)) as archive:
		archive.extractall(build, filter='data')
	tools = build / ('ambuild-' + ARCHIVES['ambuild'][0])
	vs = Path(os.environ['ProgramFiles']) / 'Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars64.bat'
	cmd = f'call "{vs}" && set "PYTHONPATH={tools}" && "{sys.executable}" fork/left4slop2/build.py sdk'
	run('powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ROOT / '.tools/affinity.ps1',
		'-Cmd', cmd, cwd=build)
	if args.probe:
		run('powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ROOT / '.tools/affinity.ps1',
			'-Cmd', cmd + ' probe', cwd=build)
	build_hooks(fork, build, args.probe)
	if args.plugins == 'common':
		sm_plugins.build_common(build, cache)
	elif args.zonemod:
		import sm_zonemod
		sm_zonemod.build_zone(build, cache)
	game = args.game or build / 'package'
	stage(fork, build, game, args.probe)
	if args.plugins == 'common':
		sm_plugins.stage_common(build, game)
	elif args.zonemod:
		sm_zonemod.stage_zone(build, game)


if __name__ == '__main__':
	main()
