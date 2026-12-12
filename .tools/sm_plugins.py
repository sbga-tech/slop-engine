# Compile pinned upstream plugins without changing their sources or importing retail binaries.
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import shutil
import subprocess
from urllib.parse import quote

import sm_gamedata

TOOLS = Path(__file__).resolve().parent


def download(url, path, sha256):
	path.parent.mkdir(parents=True, exist_ok=True)
	return sm_gamedata.fetch(path, url, sha256)


def compile_plugin(build, script, output, includes):
	compiler = build / 'sourcepawn/spcomp/windows-x86_64/spcomp.exe'
	output.parent.mkdir(parents=True, exist_ok=True)
	args = [compiler, script.name, '-o' + str(output.resolve()), *['-i' + str(path.resolve()) for path in includes]]
	print(f'Compiling {script.name}', flush=True)
	subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', TOOLS / 'affinity.ps1',
		'-Cmd', subprocess.list2cmdline(args)], cwd=script.parent, check=True)


def common_sources(cache):
	for line in (TOOLS / 'sm_common.sha256').read_text(encoding='utf-8').splitlines():
		if line.startswith('['):
			repo, ref = line[1:-1].split()
			continue
		digest, filename = line.split('  ')
		yield f'https://raw.githubusercontent.com/{repo}/{ref}/{quote(filename)}', cache / ref / filename, digest


def build_common(build, cache):
	payload = build / 'common'
	addon = payload / 'addons/sourcemod'
	include = addon / 'scripting/include'
	scripts = []
	with ThreadPoolExecutor(6) as pool:
		files = [pool.submit(download, *entry) for entry in common_sources(cache / 'cache')]
		for job in files:
			path = job.result()
			if path.suffix == '.sp':
				# AI_HardSI includes its subordinate .sp files relative to the main script.
				if path.parent.name == 'scripting' or path.parent.parent == cache / 'cache':
					scripts.append(path)
				continue
			if path.suffix == '.inc':
				target = include / path.relative_to(next(p for p in path.parents if p.name == 'include'))
			else:
				root = next(p for p in path.parents if p.name in ('translations', 'cfg', 'data'))
				target = (payload if root.name == 'cfg' else addon) / path.relative_to(root.parent)
			target.parent.mkdir(parents=True, exist_ok=True)
			shutil.copy2(path, target)
	includes = [build / 'fork/plugins/include', build / 'fork/extensions/actions/include',
		build / ('Left4DHooks-' + sm_gamedata.REF) / 'sourcemod/scripting/include', include]
	for script in scripts:
		compile_plugin(build, script, addon / 'plugins' / (script.stem + '.smx'), includes)


def stage_common(build, game):
	payload = build / 'common'
	for path in payload.rglob('*'):
		if not path.is_file():
			continue
		target = game / 'left4slop2' / path.relative_to(payload)
		if target.suffix == '.cfg' and target.exists():
			continue
		target.parent.mkdir(parents=True, exist_ok=True)
		shutil.copy2(path, target)
