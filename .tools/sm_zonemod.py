# Compile the competitive match load list from source, never the distribution's extensions or binaries.
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import re
import shutil
from urllib.parse import quote

from sm_gamedata import ZONE_INPUTS
from sm_plugins import compile_plugin, download


def sources(cache):
	repo, ref, _ = ZONE_INPUTS[0]
	for line in Path(__file__).with_suffix('.sha256').read_text(encoding='utf-8').splitlines():
		digest, path, *blob = line.split('  ')
		# Some translation files are not served by the raw endpoint.
		url = (f'https://api.github.com/repos/{repo}/git/blobs/{blob[0]}' if blob else
			f'https://raw.githubusercontent.com/{repo}/{ref}/{quote(path)}')
		yield url, cache / ref / path, digest, bool(blob)


def fetch_source(entry):
	url, path, digest, blob = entry
	if blob and not path.exists():
		import base64
		import hashlib
		import json
		import subprocess

		data = subprocess.check_output(['curl.exe', '-fsSL', '--retry', '4', '-H',
			'Accept: application/vnd.github.raw+json', url])
		if data.startswith(b'{'):
			data = base64.b64decode(json.loads(data)['content'])
		if hashlib.sha256(data).hexdigest() != digest:
			raise ValueError(f'Wrong SHA-256: {path}')
		path.parent.mkdir(parents=True, exist_ok=True)
		path.write_bytes(data)
	return download(url, path, digest)


def match_plugins(cfg):
	mode = cfg / 'cfgogl/zonemod'
	for path in [cfg / 'generalfixes.cfg', mode / 'shared_plugins.cfg', mode / 'confogl_plugins.cfg',
			cfg / 'sharedplugins.cfg']:
		for line in path.read_text(encoding='utf-8-sig').splitlines():
			match = re.match(r'\s*sm\s+plugins\s+load\s+([\w./-]+\.smx)\b', line)
			if match:
				yield Path(match[1])


def build_zone(build, cache):
	root = cache / 'cache' / ZONE_INPUTS[0][1]
	out = build / 'zone'
	with ThreadPoolExecutor(6) as pool:
		for path in pool.map(fetch_source, sources(cache / 'cache')):
			rel = path.relative_to(root)
			if 'scripting' not in rel.parts:
				target = out / rel
				target.parent.mkdir(parents=True, exist_ok=True)
				shutil.copy2(path, target)

	scripting = root / 'addons/sourcemod/scripting'
	includes = [build / 'fork/plugins/include', scripting / 'include', scripting]
	plugins = list(match_plugins(out / 'cfg'))
	if len(set(plugins)) != 191:
		raise ValueError('Incomplete ZoneMod match list')
	for plugin in [Path('plugin_manager.smx'), *plugins]:
		name = plugin.with_suffix('.sp').name
		script = scripting / name
		if not script.exists():
			script = scripting / 'sourcemod' / name
		compile_plugin(build, script, out / 'addons/sourcemod/plugins' / plugin, includes)


def stage_zone(build, game):
	# Confogl defaults to generalfixes;confogl_plugins;sharedplugins. Do not install the
	# distribution's example server.cfg (host settings, RCON password and network policy).
	mod = game / 'left4slop2'
	# FileExists without Valve filesystem lookup sees only the local mod tree.
	if not (mod / 'whitelist.cfg').exists():
		retail = Path(os.environ['ProgramFiles(x86)']) / 'Steam/steamapps/common/Left 4 Dead 2/left4dead2'
		shutil.copy2(retail / 'whitelist.cfg', mod)
	shutil.copytree(build / 'zone', mod, dirs_exist_ok=True)
