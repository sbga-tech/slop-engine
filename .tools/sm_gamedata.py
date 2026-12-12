# Compile L4D2 gamedata for our DLLs. Only names and metadata come from retail; never copy code offsets.
import argparse
from collections import defaultdict
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import tarfile
import tempfile
import uuid

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
WORKSPACE = ROOT.parents[1] if ROOT.parent.name == '.wt' else ROOT
CACHE = WORKSPACE / '.tmp/SmGamedata'
VS = Path(os.environ['ProgramFiles']) / 'Microsoft Visual Studio/18/Community'
DIA = VS / 'DIA SDK'
REF = '7672bdefc4e03a693ae7fdc06e470df41b4cc069'
SHA256 = '35186ef7ea53acdeb92a76decc85bc9b5b8adc159f7b3f9f108f952d66c95b69'
PLUGIN_INPUTS = (
	('fbef0102/L4D1_2-Plugins', '74109793a1d9c6c5ecec70630461a8a615cd000d', {
		'spawn_infected_nolimit/gamedata/spawn_infected_nolimit.txt':
			'e507328dc636bf345e69b3110e7de6bf9cddf40463f2dd97bf360794cea77d71',
		'l4dinfectedbots/gamedata/l4dinfectedbots.txt':
			'14a6f4248d06f8b15f619df3512bb4bc99cf073143b35f7d446f005b480c74f7',
		'l4d_afk_commands/gamedata/l4d_afk_commands.txt':
			'43ec07a6f211dfde60f40fd748bba10433ac29b06d37a03be3a8da49d268d613',
		'l4d_CreateSurvivorBot/gamedata/l4d_CreateSurvivorBot.txt':
			'58e63079f02ce88a85d04ad2df7ba6be4c008c2722d6800439a68617cde6774c',
		'l4d_CreateSurvivorBot/scripting/l4d_CreateSurvivorBot.sp':
			'a9112f5fe7f4e564e8dae92aa0e08e08ccd07d55c4b592ab66992effc0578644',
		'l4d_CreateSurvivorBot/scripting/include/l4d_CreateSurvivorBot.inc':
			'ef903afa19671bbc76f10620dd37af520488fbcdb049a6ef3d289417d90e3741',
		'l4dmultislots/scripting/l4dmultislots.sp':
			'b8044cb71899276d9fd489ff736e88096dfe1dc380bb254f5ffdd9cdf64b7954',
		'l4dmultislots/translations/l4dmultislots.phrases.txt':
			'a0cc3bbbddbcd296a95c912341a28b2703557a8333b91aa2940a7a0e902aca51',
		'l4d_unreservelobby/scripting/l4d_unreservelobby.sp':
			'c7b255a167c8bc0200545a40b95043764a5b65138148c5b775ae25673c384b77',
	}),
	('SirPlease/L4D2-Competitive-Rework', '85139a242fafc913add3862c7066880b0ed9b991', {
		'addons/sourcemod/gamedata/boomer_horde_equalizer.txt':
			'f04f4c88a53a015543d5eb1483c7e2c2d468ab068b6331e9bcc27f7c8ffa885d',
		'addons/sourcemod/gamedata/fix_pill_pass.txt':
			'6ef940780eaee587c83cf38a59654b799e4f3099eaaf9e41535e5917531e1432',
		'addons/sourcemod/gamedata/l4d2_boomer_ladder_fix.txt':
			'163759591e64e84a0ee62468aaf4e4f62ef4b0400df3b10c0f8bd6f036cc7a03',
		'addons/sourcemod/gamedata/l4d2_ladderrambos.txt':
			'ccb9256834d26f4ff394e740f52c21860e0ad223eb3c93449f0c4e8518736d66',
		'addons/sourcemod/gamedata/l4d2_notankautoaim.txt':
			'4a47a1b2fb446d16f9d78bab5ced4b1292986f9b6bddfe4702441762c14e0b15',
		'addons/sourcemod/gamedata/l4d2_null_cusercmd_fix.txt':
			'ee6e3296c6312536f08cb6295e12573ba1d4aeed4d38a4105d71a62603f4d8ba',
		'addons/sourcemod/gamedata/l4d2_rock_trace_unblock.txt':
			'da780ed5bcf036239ebf5f1c02401caa25ed6a4049a7be9c18374df0adc108d7',
		'addons/sourcemod/gamedata/l4d2_spit_spread_patch.txt':
			'0a53764396d5f100cf6786833bd932f9fc9502b7e3161dd80c45e2ed7059f3bb',
		'addons/sourcemod/gamedata/l4d2_static_shotgun_spread.txt':
			'0c219ec433a10e5389d947ee03e2aa1855c83e4ad2ceb82e5fcc1719820d6514',
		'addons/sourcemod/gamedata/l4d_consistent_escaperoute.txt':
			'35bc241a5cd16e6960613c3572c4403110bfdada12ea44af6d158006c1a8858b',
		'addons/sourcemod/gamedata/l4d_fix_finale_breakable.txt':
			'656de15997a6a90f2e90c593987595338f2412779dc1d59eafb412049ebdfa56',
		'addons/sourcemod/gamedata/l4d_fix_punch_block.txt':
			'6f21fd036accec619f3ce2d193f4ebc7e4f1bd1a36886c72455144bfdfc63e89',
		'addons/sourcemod/gamedata/l4d_prop_touching_rules.txt':
			'4984de71ee00557c62a106e3519b3518c870d0cc12b1e9015655bc2f0c18ab3e',
		'addons/sourcemod/gamedata/l4d_static_punch_getup.txt':
			'398c22fbdede06c5a0333d9971b898b404a43629cdf597feef0cb2878e8738a3',
		'addons/sourcemod/gamedata/l4d_tongue_block_fix.txt':
			'b51739eb67467b79b8d74e00556ed764530565173e5031501dc283f6196dadc4',
	}),
)
ZONE_INPUTS = (
	('SirPlease/L4D2-Competitive-Rework', '85139a242fafc913add3862c7066880b0ed9b991', {
		'addons/sourcemod/gamedata/checkpoint-rage-control.txt':
			'9c47e7d8e6efdcdb7e96a3277bf423c27f4ae73fee347c068250a02cc72b98c3',
		'addons/sourcemod/gamedata/command_buffer.games.txt':
			'7250d34a9bf216039664c629a199e8c5a3523b771d559051c5fd26841f7e3877',
		'addons/sourcemod/gamedata/firebulletsfix.games.txt':
			'dab07ee6fdaa49ed271255a1adbd10a5a0cc07cfb12b145f716f9a5a6311b005',
		'addons/sourcemod/gamedata/l4d2_allow_cs_weapons.txt':
			'62f5a12199bcd32dba72f2ffe1547768f1d144bbf5e90b9e7124e06d269aefb6',
		'addons/sourcemod/gamedata/l4d2_block_autoaim.txt':
			'bc4d262de5131217a004e56e474b0f6d918ca847d67bf19d3dd62e3b037ab668',
		'addons/sourcemod/gamedata/l4d2_bw_rock_hit.txt':
			'e4aa0e052cd7365d7695d83709ca2fdbfd54c4f30b6d2820606244a7eca2d8fe',
		'addons/sourcemod/gamedata/l4d2_car_alarm_bots.txt':
			'224367937e959f9e735706ee5a4e3c71f89043424ea690ef912472d99b78d699',
		'addons/sourcemod/gamedata/l4d2_cdirector.txt':
			'ccac7426763699198fa4b799bb05fbeb21b920565754c0a07b60fb7350f4108a',
		'addons/sourcemod/gamedata/l4d2_charge_target_fix.txt':
			'49eda201fae211086737c1991ae5027b674e685ff5be76fd74caa693503f39ef',
		'addons/sourcemod/gamedata/l4d2_dominators.txt':
			'ccc56cb9cf3707d3bd5ebc959deaa4a9e043a30b5f23b53f6786ba45ee234043',
		'addons/sourcemod/gamedata/l4d2_fix_changelevel.txt':
			'3198b32cd5ef3bc77cfb468a2fe387e623e942a58e6f6491583e51872e318766',
		'addons/sourcemod/gamedata/l4d2_fix_tank_rock_handoff.txt':
			'32691f7c774f7618115ef001e30a39ae4b4dfb555b55fbd0eb4848b8d6ad4f5a',
		'addons/sourcemod/gamedata/l4d2_fullupdate_fix.txt':
			'f958fbbf445c4a3ce0d5419338a8a7033812abf42400a27c9057b51be495427f',
		'addons/sourcemod/gamedata/l4d2_getup_fixes.txt':
			'72db07964b3a13aa118f23214494c055399c4a62227eafc62af373406264de6b',
		'addons/sourcemod/gamedata/l4d2_hittable_control.txt':
			'2db7bdc6d03b1e26dd21b9788a40c7467b5ed1b49233b6008d953f152bcc19b1',
		'addons/sourcemod/gamedata/l4d2_hltv_crash_fix.txt':
			'095e8c8339b6eda1e642a7723b6288b3238b1f9e1f3bb7558304caa52a217213',
		'addons/sourcemod/gamedata/l4d2_lagcomp_manager.txt':
			'e0567359918ad908a1413b92721453051a84492af520f4cdd1142c0c782de5d9',
		'addons/sourcemod/gamedata/l4d2_pistol_delay.txt':
			'7c266bc1cb1bf6cb089018b1754c8ff1b9d326a06b04dec580135f635283ea76',
		'addons/sourcemod/gamedata/l4d2_scripted_tank_stage_fix.txt':
			'97981af8d9c23844db4dfafcdc1678b7494fc58265f8ad83ff260164489cb59b',
		'addons/sourcemod/gamedata/l4d2_si_ability.txt':
			'1d256e74435463c86807658408205328b7ec270d233fa9a0bb986bd874c26a1d',
		'addons/sourcemod/gamedata/l4d2_voice_mechanics_fix.txt':
			'7842ac295dc1924b465532658ab0fad4c4a487c0dc791f0d2792ec0adbbe64ef',
		'addons/sourcemod/gamedata/l4d2_vomit_collision_fix.txt':
			'9c37bb84e4a8230116315cf515ccc10679bdeb1aaf4d9195294782ae07c775ae',
		'addons/sourcemod/gamedata/l4d2_weapon_attributes.txt':
			'7f75340700e6aa5051dd1050310af9c708457ca67604a5bfb035c8d1a0bde13f',
		'addons/sourcemod/gamedata/l4d2_zombiemanager.txt':
			'7f06e398eae9dc878ecc9f59b9c0842064233f7a0f6742dc7a3870bcceb8de0f',
		'addons/sourcemod/gamedata/l4d_console_spam.txt':
			'86e7eb8d243998b74d0fb7ddfd6d4c6e116431762fd05daab3806d3bafac3e2d',
		'addons/sourcemod/gamedata/l4d_fix_common_shove.txt':
			'f1e79d5c20fffb14f33bb8791695a2b62b5db1da6468dea3b2bbb6c2d631185a',
		'addons/sourcemod/gamedata/l4d_fix_prop_los.txt':
			'5e91141109a419092e4d4922b947596e3d52257a77ddf31f96eb5e18c10b3604',
		'addons/sourcemod/gamedata/l4d_fix_rocket_jump.txt':
			'5d4797868b25edd342688d014542d0e9c843c9835200b50fa4846a83654a45ef',
		'addons/sourcemod/gamedata/l4d_fix_rotated_physblocker.txt':
			'3ee10cf36a75bad693e9ba2716f04a329a8008912bb147c5ab8a6a43ec077a5b',
		'addons/sourcemod/gamedata/l4d_fix_saferoom_ghostspawn.txt':
			'd71dc0deb5461540956daf961132d7738da7fa895a6486ebab0bbcb5a54af61e',
		'addons/sourcemod/gamedata/l4d_fix_shove_duration.txt':
			'0b2c199a544cd06abe692cd1d863ba388431c4c60c86bce7b857d234bbe05ec3',
		'addons/sourcemod/gamedata/l4d_fix_stagger_dir.txt':
			'a3b453de2edac9f6c08d14c7bd04ea41280297acd988d8877cb28d2f7be9e7c8',
		'addons/sourcemod/gamedata/l4d_tongue_bend_fix.txt':
			'dd32f11ff44a0372c23ef4e5186467144e692860a7aa358a62f7100b0903ec66',
		'addons/sourcemod/gamedata/l4d_wlimits.txt':
			'4a4ef495da145bb3586f27a3a555077deb4817f620eb9563de4d944a631e7092',
		'addons/sourcemod/gamedata/left4dhooks.l4d2.txt':
			'e77d37fc1a4ec8238944fdc932310aac88a724ad14e7644d1ed7f232407da689',
		'addons/sourcemod/gamedata/lux_library.txt':
			'e2a0ec91d808180063b26a04c97737ee3f756133668f9b30e972e61880c7e94e',
		'addons/sourcemod/gamedata/weapon_spawn_duplicate_fix.txt':
			'1a6d726a2ef79d1f7ad62415bce92e0af893beaac5d02e82ed2f1d2c224491b5',
	}),
)


def fetch(path, url, digest):
	if not path.exists():
		partial = path.with_suffix('.part')
		subprocess.run(['curl.exe', '-fsSL', '-C', '-', '--retry', '20', '--retry-all-errors', '-o', partial,
			url], check=True)
		if hashlib.sha256(partial.read_bytes()).hexdigest() != digest:
			raise ValueError(f'Wrong SHA-256: {partial}')
		partial.replace(path)
	elif hashlib.sha256(path.read_bytes()).hexdigest() != digest:
		raise ValueError(f'Wrong SHA-256: {path}')
	return path


def plugin_files(sources=False, zonemod=False):
	# Staging only needs gamedata. Acceptance builds also use the sources from the same revision.
	for repo, ref, files in PLUGIN_INPUTS + (ZONE_INPUTS if zonemod else ()):
		for filename, digest in files.items():
			if not sources and '/gamedata/' not in filename:
				continue
			path = CACHE / ref / filename
			path.parent.mkdir(parents=True, exist_ok=True)
			fetch(path, f'https://raw.githubusercontent.com/{repo}/{ref}/{filename}', digest)
			yield path, f'{repo} {ref} {filename} sha256 {digest}'


def hooks_archive():
	return fetch(CACHE / f'Left4DHooks-{REF}.tar.gz',
		f'https://codeload.github.com/SilvDev/Left4DHooks/tar.gz/{REF}', SHA256)


def hooks():
	path = hooks_archive()
	with tarfile.open(path) as archive:
		for name in ('left4dhooks.l4d2', 'lux_library'):
			with archive.extractfile(f'Left4DHooks-{REF}/sourcemod/gamedata/{name}.txt') as f:
				yield name, games(f.read().decode('utf-8-sig'))


def codeview(dll):
	# Use the PE debug directory, not the potentially stale absolute PDB path in its RSDS record.
	data = dll.read_bytes()
	pe, = struct.unpack_from('<I', data, 60)
	machine, count = struct.unpack_from('<HH', data, pe + 4)
	if machine not in (0x14c, 0x8664):
		raise ValueError(f'Expected x86 or x64 DLL: {dll}')
	directories = 96 if machine == 0x14c else 112
	debug, length = struct.unpack_from('<II', data, pe + 24 + directories + 6 * 8)
	opt_size, = struct.unpack_from('<H', data, pe + 20)
	for i in range(count):
		base, size, start = struct.unpack_from('<III', data, pe + 24 + opt_size + 40 * i + 12)
		if base <= debug < base + size:
			for j in range(0, length, 28):
				kind, _, _, pos = struct.unpack_from('<IIII', data, start + debug - base + j + 12)
				if kind == 2 and data[pos:pos+4] == b'RSDS':
					return data[pos+4:pos+24]
	raise ValueError(f'No PDB identity: {dll}')


def layout_dll(build):
	# Release server header environment without the x64 platform defines or runtime.
	# Link only to package the compiler's type stream into a DIA-readable PDB.
	vc = VS / 'VC/Auxiliary/Build/vcvarsall.bat'
	src = ROOT / 'src'
	server = src / 'game/server'
	includes = [server / p for p in ('nextbot', 'nextbot/player', 'nextbot/path', 'terror', '.', 'cstrike',
		'cstrike/bot', 'cstrike/bot/states', 'cstrike/control', 'cstrike/hostage', 'generated_proto')]
	includes += [src / p for p in ('game/shared/terror', 'common', 'public', 'public/tier0', 'public/tier1',
		'thirdparty/protobuf-2.5.0/src', 'game/shared', 'utils/common', 'game/shared/cstrike/control',
		'game/shared/cstrike', 'game/shared/cstrike/bot')]
	defines = ('VPC CSTRIKE_REL_BUILD=1 RAD_TELEMETRY_DISABLED SURVIVAL_MODE_ENABLED=1 WIN32 NDEBUG _WINDOWS '
		'_USRDLL _CRT_SECURE_NO_DEPRECATE DLLNAME=server COMPILER_MSVC COMPILER_MSVC32 _DLL_EXT=.dll AVI_VIDEO WMV_VIDEO '
		'PROTOBUF GAME_DLL VECTOR VERSION_SAFE_STEAM_API_INTERFACES BOTS CSTRIKE_DLL TERROR TERRORANIMSTATE '
		'LEFT4DEAD _DLL_PREFIX= _EXTERNAL_DLL_EXT=.dll VPCGAME=l4d2 VPCGAMECAPS=L4D2')
	flags = ' '.join(f'/external:I"{path}"' for path in includes)
	cmd = (f'call "{vc}" amd64_x86 10.0.26100.0 -vcvars_ver=14.44 && '
		f'cl /nologo /std:c++17 /MD /Zi /Gy /Gw /Zc:inline /W4 /external:W0 {flags} '
		+ ' '.join('/D' + d for d in defines.split()) +
		f' "{TOOLS}/sm_layout.cpp" ucrt.lib /link /out:sm_layout.dll /dll /debug:full /opt:ref /incremental:no')
	subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', TOOLS / 'affinity.ps1',
		'-Cmd', cmd], cwd=build, check=True)
	return build / 'sm_layout.dll'


def symbols(game, build):
	vc = VS / 'VC/Auxiliary/Build/vcvars64.bat'
	cmd = (f'call "{vc}" && cl /nologo /EHsc /O2 /W4 /std:c++17 /external:I"{DIA}/include" /external:W0 '
		f'"{TOOLS}/sm_symbols.cpp" ole32.lib oleaut32.lib')
	subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', TOOLS / 'affinity.ps1',
		'-Cmd', cmd], cwd=build, check=True)
	index = defaultdict(set)
	ids = {}
	for lib in ('x86', 'server', 'engine', 'engine_ds'):
		dll = layout_dll(build) if lib == 'x86' else (
			game / ('left4slop2' if lib == 'server' else '') / 'bin/x64' / (lib + '.dll'))
		if lib == 'engine_ds' and not dll.exists():
			continue
		identity = codeview(dll)
		if lib != 'x86':
			ids[lib] = identity.hex()
		guid = '{' + str(uuid.UUID(bytes_le=identity[:16])) + '}'
		age = str(int.from_bytes(identity[16:], 'little'))
		output = subprocess.check_output([build / 'sm_symbols.exe', DIA / 'bin/amd64/msdia140.dll',
			dll.with_suffix('.pdb'), guid, age])
		for line in output.decode('ascii', errors='replace').splitlines():
			kind, value, name, *args = line.split('\t')
			index[lib, kind, name].add(int(value))
			if kind == 'B':
				index[lib, 'bases', name].add((int(value), args[0]))
			elif kind == 'FIELD':
				index[lib, 'fields', name].add((int(value), args[0]))
			elif kind == 'MEM':
				field, size, stride, category, target = args
				index[lib, 'members', name].add((field, int(value), int(size), int(stride), category, target))
			elif kind == 'OBJECT':
				index[lib, 'object', (name, int(args[0]))].add(args[1])
			elif kind in ('ABI', 'VABI'):
				index[lib, 'prototype', (kind, int(value), name)].add(args[0])
				index[lib, 'shape', (kind, int(value), name)].add(args[1])
				if kind == 'ABI':
					index[lib, 'rva-type', int(value)].add(args[0])
					index[lib, 'result', int(value)].add(args[1].split('|')[0])
			if kind == 'V':
				index[lib, kind, name + '/' + str(int(args[0]) - 1)].add(int(value))
		if index[lib, 'WORD', 'pointer'] != {4 if lib == 'x86' else 8}:
			raise ValueError(f'Unexpected machine for {dll}')
	return index, ids


def parse(text):
	# Keep duplicate sections, including repeated #default, #supported/game and argument lists.
	tokens = iter(re.findall(r'"(?:\\.|[^"\\])*"|//[^\n]*|/\*.*?\*/|[{}]|[^\s{}"]+', text, re.S))
	tokens = iter(t.strip('"') for t in tokens if not t.startswith(('//', '/*')))

	def section(nested):
		items = []
		for key in tokens:
			if key == '}':
				if not nested:
					raise ValueError('Unexpected closing brace')
				return items
			value = next(tokens)
			items.append((key, section(True) if value == '{' else value))
		if nested:
			raise ValueError('Unclosed gamedata section')
		return items
	return section(False)


def supported(filters):
	for key in ('engine', 'game'):
		tags = [value for field, value in filters if field == key]
		if tags and 'left4dead2' not in tags:
			return False
	return True


def games(text):
	result = defaultdict(dict)
	for name, sections in dict(parse(text))['Games']:
		if name not in ('*', '#default', 'left4dead2'):
			continue
		for group, items in sections:
			if group == '#supported':
				if not supported(items):
					break
			else:
				result[group].update(items)
	return result


def source(folder):
	if not folder.is_dir():
		return games(Path(str(folder) + '.txt').read_text('utf-8-sig'))
	master = parse((folder / 'master.games.txt').read_text('utf-8-sig'))
	result = defaultdict(dict)
	for name, filters in dict(master)['Game Master']:
		if supported(filters):
			for group, entries in games((folder / name).read_text('utf-8-sig')).items():
				result[group].update(entries)
	return result


# Only use an unqualified key where it is actually the symbol. Pin overloaded names to MSVC's full
# parameter-bearing spelling, rather than picking the first of several same-name RVAs.
ALIASES = {
	'FlashLightTurnOn': 'CCSPlayer::FlashlightTurnOn',
	'CWeaponAmmoSpawn_Use': 'CWeaponAmmoSpawn::Use',
	'PhysDisableEntityCollisions': '?PhysDisableEntityCollisions@@YAXPEAVCBaseEntity@@0@Z',
	**{'CLagCompensationManager_' + name: 'CLagCompensationManager::' + name for name in
		('StartLagCompensation', 'FinishLagCompensation', 'AddAdditionalEntity', 'RemoveAdditionalEntity')},
	'SurvivorBot::IsReachable': '?IsReachable@SurvivorBot@@QEBA_NAEBVVector@@@Z',
	'CTerrorGameRules::GetNumChaptersForMissionAndMode': 'GetNumChaptersForMissionAndMode',
	'LevelShutdown': 'CServerGameDLL::LevelShutdown', 'EntityFactory': 'EntityFactoryDictionary',
	'CBaseTempEntity': 'CBaseTempEntity::CBaseTempEntity', 's_pTempEntities': 'CBaseTempEntity::s_pTempEntities',
	'FindEntityByClassname': 'CGlobalEntityList::FindEntityByClassname', 'FireOutput': 'CBaseEntityOutput::FireOutput',
	'LookupAttachment': 'CBaseAnimating::LookupAttachment', 'ForceNextStage': 'CDirector::ForceNextStage',
	'NavAreaTravelDistance': 'NavAreaTravelDistance<ShortestPathCost>',
	'NavAreaBuildPath': 'NavAreaBuildPath<ShortestPathCost>',
	'NavAreaBuildPath_ShortestPathCost': 'NavAreaBuildPath<ShortestPathCost>',
	'CThrow::ActivateAbililty': 'CThrow::ActivateAbility', 'Vocalize': 'CTerrorPlayer::Vocalize',
	'StartChangeLevel': 'InfoChangelevel::StartChangeLevel', 'EngineAddr': 'engine',
	'WeaponInfoDatabase': 'm_WeaponInfoDatabase', 'CMeleeWeaponInfoStore': 'g_MeleeWeaponInfoStore',
	'GiveNamedItem': 'CTerrorPlayer::GiveNamedItem', 'GetMaxHumanPlayers': 'CTerrorGameRules::GetMaxHumanPlayers',
	'GetPlayerLimits': 'CServerGameClients::GetPlayerLimits',
	'GetMasterServerPlayerCounts': 'CBaseServer::GetMasterServerPlayerCounts',
	'CDirectorScavengeMode_OnBeginRoundSetupTime': 'CDirectorScavengeMode::OnBeginRoundSetupTime',
	'CTerrorGameRules_ResetRoundNumber': 'CTerrorGameRules::ResetRoundNumber',
	'CTerrorGameRules_SetRoundEndTime': 'CTerrorGameRules::SetRoundEndTime', 'IsFinale': 'CDirector::IsFinale',
	'OnVersusRoundStarted': 'CDirectorVersusMode::OnVersusRoundStarted',
	'GetMissionCurrentMap': 'CTerrorGameRules::GetMissionCurrentMap',
	'CBaseClient_GetNetworkIDString': 'CBaseClient::GetNetworkIDString',
	'CEntityDissolve::Create': '?Create@CEntityDissolve@@SAPEAV1@PEAVCBaseEntity@@PEBDMHPEA_N@Z',
	'CNavMesh::GetNearestNavArea': '?GetNearestNavArea@CNavMesh@@QEBAPEAVCNavArea@@AEBVVector@@_NM111@Z',
	'CGlobalEntityList::FindEntityByClassnameWithin':
		'?FindEntityByClassnameWithin@CGlobalEntityList@@QEAAPEAVCBaseEntity@@PEAV2@PEBDAEBVVector@@M@Z',
	'ZombieManager::SpawnSpecial': '?SpawnSpecial@ZombieManager@@QEAAPEAVCTerrorPlayer@@W4ZombieClassType@@'
		'AEBVVector@@AEBVQAngle@@@Z',
	'ZombieManager::SpawnSpecial_Clone': '?SpawnSpecial@ZombieManager@@QEAAPEAVCTerrorPlayer@@W4ZombieClassType@@'
		'PEBVTerrorNavArea@@AEBVQAngle@@@Z',
	'ZombieManager::SpawnTank': '?SpawnTank@ZombieManager@@QEAAPEAVCTerrorPlayer@@AEBVVector@@AEBVQAngle@@@Z',
	'ZombieManager::SpawnWitch': '?SpawnWitch@ZombieManager@@QEAAPEAVCBaseCombatCharacter@@AEBVVector@@AEBVQAngle@@@Z',
	'CDirector::AddSurvivorBot': '?AddSurvivorBot@CDirector@@QEBAXW4SurvivorCharacterType@@@Z',
	'CDirector::GetScriptValueInt': '?GetScriptValue@CDirector@@QEAAHPEBDH@Z',
	'CDirector::GetScriptValueFloat': '?GetScriptValue@CDirector@@QEAAMPEBDM@Z',
	'CDirector::GetScriptValueVector': '?GetScriptValue@CDirector@@QEAA?AVVector@@PEBDV2@@Z',
	'CDirector::GetScriptValueString': '?GetScriptValue@CDirector@@QEAAPEBDPEBD0PEADH@Z',
	'CNavMesh::GetNavArea': '?GetNavArea@CNavMesh@@QEBAPEAVCNavArea@@AEBVVector@@M@Z',
	'CNavArea::ConnectTo': '?ConnectTo@CNavArea@@QEAAXPEAV1@W4NavDirType@@@Z',
	'CNavArea::IsConnected': '?IsConnected@CNavArea@@QEBA_NPEBV1@W4NavDirType@@@Z',
	'CBaseAnimating::GetAttachment': '?GetAttachment@CBaseAnimating@@QEAA_NHAEAVVector@@AEAVQAngle@@@Z',
}

# DIA reports vtable offsets at the declaration introducing the virtual, not at an override.
VIRTUAL = {
	'Weapon_ShootPosition': 'CBaseCombatCharacter::Weapon_ShootPosition',
	'CTerrorPlayer::OnVoiceTransmit': 'CBasePlayer::OnVoiceTransmit',
	'CTerrorPlayer::CreateNoise': 'CCSPlayer::CreateNoise',
	'CTerrorPlayerAnimState::ResetMainActivity': 'CMultiPlayerAnimState::ResetMainActivity',
	**{name: name for name in (
		'CBaseAbility::OnTouch', 'CBaseAbility::OnOwnerTakeDamage', 'CBaseAbility::ActivateAbility',
		'CBaseEntity::MyNextBotPointer', 'CBaseEntity::PhysicsSolidMaskForEntity', 'CBaseEntity::TestHitboxes',
		'INextBot::GetBodyInterface', 'INextBot::GetLocomotionInterface', 'CWeaponSpawn::GiveItem',
		'CTerrorGun::GetRateOfFire', 'CTerrorGun::IsFullyAutomatic')},
	'CTankRock::BounceTouch': 'CBaseGrenade::BounceTouch',
	'Action<Tank>::FirstContainedResponder': 'INextBotEventResponder::FirstContainedResponder',
	'TankIdle::GetName': 'Action<Tank>::GetName',
	'CBaseCombatWeapon::Holster': 'CBaseCombatWeapon::Holster',
	'CBaseCombatWeapon::AbortReload': 'CBaseCombatWeapon::AbortReload',
	'SetUserCvar': 'CBaseClient::SetUserCVar', 'SetClientName': 'CBaseClient::SetName',
	'TE_GetServerClass': 'CBaseTempEntity::GetServerClass', 'SetEntityModel': 'CBaseEntity::SetModel',
	'PlayerRunCmd': 'CBasePlayer::PlayerRunCommand', 'WeaponEquip': 'CBaseCombatCharacter::Weapon_Equip',
	'CommitSuicide': 'CBasePlayer::CommitSuicide/2', 'Reload': 'CBaseCombatWeapon::Reload',
	'CTerrorPlayer::GetLastKnownArea': 'CBaseCombatCharacter::GetLastKnownArea',
	'CTerrorPlayer::Deafen': 'CCSPlayer::Deafen', 'CBaseServer::GetClient': 'IServer::GetClient',
	'CSquirrelVM::GetValue': 'IScriptVM::GetValue(char*)',
}
for owner, methods in {
	'CBaseEntity': 'GetDataDescMap SetOwnerEntity Teleport GetVelocity EyeAngles AcceptInput Activate Blocked '
		'EndTouch FireBullets GetMaxHealth OnTakeDamage SetTransmit ShouldCollide Spawn StartTouch Think Touch '
		'TraceAttack Use VPhysicsUpdate',
	'CBasePlayer': 'GiveNamedItem PreThink PostThink', 'CBaseAnimating': 'Ignite Extinguish GetAttachment',
	'CBaseCombatCharacter': 'RemovePlayerItem Weapon_GetSlot GiveAmmo OnTakeDamage_Alive Weapon_CanSwitchTo '
		'Weapon_CanUse Weapon_Drop Weapon_Equip Weapon_Switch',
}.items():
	VIRTUAL.update({name: owner + '::' + name for name in methods.split()})

MEMBER = {
	'Tank::GetIntentionInterface::Intention': 'Tank::m_intention',
	'WitchAttack::handle:52': 'WitchAttack::m_victimEntity',
	'CDirectorScriptedEventManager->m_PostMobDelayTimer': 'CDirectorScriptedEventManager::m_panicStageTimer',
	'CDirectorScriptedEventManager::m_tankSpawning': 'CDirectorScriptedEventManager::m_isWaitingForTankToSpawn',
	'CDirector::m_mapDurationTimer': 'CDirector::m_scenarioElapsedTime',
	'CDirector::m_flTotalMissionElaspedTime': 'CDirector::m_previousScenarioElapsedTime',
	'CDirector::m_szOriginalMap': 'CDirector::m_originalMapName',
	'CDirector::m_bLastSurvivorLeftStartArea': 'CDirector::m_haveAllSurvivorsLeftSafeArea',
	'ZombieManager->m_nPendingMobCount': 'ZombieManager::m_pendingMobCount',
	'CLunge->m_blockMidPounce': 'CLunge::m_didLungeIntoPlayer',
	'CTerrorPlayerAnimState::m_bCharged': 'CTerrorPlayerAnimState::m_bHitByCharger',
	'm_flEyeYaw': 'CMultiPlayerAnimState::m_flEyeYaw',
	'CDirector::m_nFirstClassIndex': 'CDirector::m_iInfectedFirstSlot',
	'EntInfo': 'CBaseEntityList::m_EntPtrArray', 'EntityListeners': 'CGlobalEntityList::m_entityListeners',
	'm_lifeState': 'CBaseEntity::m_lifeState', 'm_iHealth': 'CBaseEntity::m_iHealth',
	'GetTEName': 'CBaseTempEntity::m_pszName', 'GetTENext': 'CBaseTempEntity::m_pNext',
	'InfoChanged': 'CBaseClient::m_bConVarsChanged', 'LobbyReservationOffset': 'CBaseServer::m_nReservationCookie',
	'm_iszScriptId': 'CDirector::m_Scripts', 'EHandleOffset': 'CBaseEntity::m_RefEHandle',
	'm_rescueCheckTimer': 'CDirector::m_rescueTimer', 'm_PendingMobCount': 'ZombieManager::m_pendingMobCount',
	'MobSpawnTimer': 'CDirector::m_mobSpawnTimer', 'OnBeginRoundSetupTime': 'CDirectorScavengeMode::m_roundSetupTimer',
	'VersusMaxCompletionScore': 'CTerrorGameRules::m_iVersusMaxCompletionScore',
	'm_iWitchCount': 'CDirector::m_witchCount', 'm_iTankCount': 'CDirector::m_tankCount',
	'm_iCampaignScores': 'CDirectorVersusMode::m_iVersusCampaignScore',
	'm_iCampaignScores2': 'CTerrorGameRules::m_iCampaignScore', 'm_iChapterScores': 'CTerrorGameRules::m_iChapterScore',
	'm_fTankSpawnFlowPercent': 'CDirectorVersusMode::m_flTankSpawningFlow',
	'm_fWitchSpawnFlowPercent': 'CDirectorVersusMode::m_flWitchSpawningFlow',
	'm_iTankPassedCount': 'CDirector::m_iTankAttempts', 'm_bTankThisRound': 'CDirectorVersusMode::m_bSpawnVersusTank',
	'm_bWitchThisRound': 'CDirectorVersusMode::m_bSpawnVersusWitch',
	'OvertimeGraceTimer': 'CDirectorScavengeMode::m_scavengeOvertimeGraceTimer',
	'InvulnerabilityTimer': 'CTerrorPlayer::m_invulnerabilityTimer', 'm_iTankTickets': 'CTerrorPlayer::m_tankTickets',
	'm_iShovePenalty': 'CTerrorPlayer::m_iShovePenalty', 'm_fNextShoveTime': 'CTerrorPlayer::m_flNextShoveTime',
	'm_preIncapacitatedHealth': 'CTerrorPlayer::m_preIncapacitatedHealth',
	'm_preIncapacitatedHealthBuffer': 'CTerrorPlayer::m_preIncapacitatedHealthBuffer',
	'm_maxFlames': 'CInferno::m_nMaxFlames', 'm_fMapMaxFlowDistance': 'TerrorNavMesh::m_maxFlowDistance',
	'm_flow': 'TerrorNavArea::m_flowDistance', 'm_intensity': 'CTerrorPlayer::m_intensity',
	'm_chapter': 'CDirector::m_mapNumber', 'm_spawnAttributes': 'TerrorNavArea::m_spawnAttributes',
	'L4D2CountdownTimer_MobSpawnTimer': 'CDirector::m_mobSpawnTimer',
	'L4D2CountdownTimer_VersusStartTimer': 'CDirectorVersusMode::m_versusForceStartTimer',
	'L4D2CountdownTimer_UpdateMarkersTimer': 'CDirectorVersusMode::m_MarkerUpdateTimer',
	'L4D2CountdownTimer_SurvivalSetupTimer': 'CDirectorSurvivalMode::m_survivalSetupTimer',
	'CDirectorSurvivalMode::m_iSetupNotifyTime': 'CDirectorSurvivalMode::m_nNextSetupTimeWarning',
	'CTerrorPlayer::m_PlayerAnimState': 'CCSPlayer::m_PlayerAnimState',
	'CTerrorPlayerAnimState::m_bIsCustomSequence': 'CTerrorPlayerAnimState::m_bCustomSequence',
	'L4D2IntWeapon_Damage': 'CCSWeaponInfo::m_iDamage', 'L4D2IntWeapon_Bullets': 'CCSWeaponInfo::m_iBullets',
	'L4D2IntWeapon_ClipSize': 'FileWeaponInfo_t::iMaxClip1',
	'L4D2IntWeapon_DefaultSize': 'FileWeaponInfo_t::iDefaultClip1',
	'L4D2IntWeapon_Bucket': 'FileWeaponInfo_t::iSlot', 'L4D2IntWeapon_Tier': 'CCSWeaponInfo::m_WeaponTier',
	'L4D2IntWeapon_Type': 'CCSWeaponInfo::m_WeaponType', 'L4D2IntWeapon_AmmoType': 'FileWeaponInfo_t::iAmmoType',
	'L4D2FloatWeapon_MaxPlayerSpeed': 'CCSWeaponInfo::m_flMaxSpeed',
	'L4D2FloatWeapon_PenetrationMaxDist': 'CTerrorWeaponInfo::m_penetrationMaxDistance',
	'L4D2FloatWeapon_CharPenetrationMaxDist': 'CTerrorWeaponInfo::m_characterPenetrationMaxDistance',
	'L4D2FloatWeapon_GainRange': 'CTerrorWeaponInfo::m_flGainRange',
	'L4D2BoolMeleeWeapon_Decapitates': 'CMeleeWeaponInfo::m_bDecapitates',
	'L4D2IntMeleeWeapon_DamageFlags': 'CMeleeWeaponInfo::m_iDamageFlags',
	'L4D2IntMeleeWeapon_RumbleEffect': 'CMeleeWeaponInfo::m_iRumbleEffect',
	'L4D2FloatMeleeWeapon_Damage': 'CMeleeWeaponInfo::m_flDamage',
	'L4D2FloatMeleeWeapon_RefireDelay': 'CMeleeWeaponInfo::m_flFireDelay',
	'L4D2FloatMeleeWeapon_WeaponIdleTime': 'CMeleeWeaponInfo::m_flWeaponIdleTime',
}
for name in ('ScavengeMode', 'VersusMode', 'SurvivalMode', 'ScriptedEventManager', 'ItemManager', 'MusicBanks',
		'SessionManager', 'ChallengeMode'):
	MEMBER[name + 'Ptr'] = 'CDirector::m_p' + name
for name in ('Range', 'RangeModifier', 'CycleTime'):
	MEMBER['L4D2FloatWeapon_' + name] = 'CCSWeaponInfo::m_fl' + name
for name in ('SpreadPerShot', 'MaxSpread', 'SpreadDecay', 'MinDuckingSpread', 'MinStandingSpread', 'MinInAirSpread',
		'MaxMovementSpread', 'PenetrationNumLayers', 'PenetrationPower', 'VerticalPunch', 'HorizontalPunch',
		'ReloadDuration'):
	MEMBER['L4D2FloatWeapon_' + name] = 'CTerrorWeaponInfo::m_' + name[0].lower() + name[1:]

# Each expression is a sum of PDB layout components. SpecialTypeToIndex is zero-based, but
# ZombieClassType includes ZOMBIE_NORMAL before the six specials (terrorshared.h:156-168,216).
COMPOSITE = {
	'm_attributeFlags': ('CNavArea::CNavAreaCriticalData', 'CNavAreaCriticalData::m_attributeFlags', 1),
	'L4D2FloatWeapon_ScatterPitch': ('CTerrorWeaponInfo::m_pelletScatter', 'QAngle::x', 1),
	'L4D2FloatWeapon_ScatterYaw': ('CTerrorWeaponInfo::m_pelletScatter', 'QAngle::y', 1),
}
for i, zombie in enumerate(('Smoker', 'Boomer', 'Hunter', 'Spitter', 'Jockey', 'Charger')):
	COMPOSITE[f'L4D2CountdownTimer_{zombie}SpawnTimer'] = (
		'CDirector::m_inhibitSpawnTimer', 'sizeof(CountdownTimer)', i)
	COMPOSITE[f'L4D2IntervalTimer_{zombie}DeathTimer'] = (
		'CDirector::m_timeSinceSpecialKilled', 'sizeof(IntervalTimer)', i + 1)

PATCH_KEYS = {f'CTerrorPlayer::{method}::{suffix}' for method in ('CanBecomeGhost', 'RoundRespawn')
	for suffix in ('Offset', 'Bytes', 'Count')}


# Indirections are semantic (object vs pointer global), never retail instruction operand offsets.
POINTERS = {'CDirector': 'TheDirector', 'ZombieManager': 'TheZombieManager', 'EngineAddr': 'EngineAddr',
	'lagcompensation': 'lagcompensation',
	'GameRules': 'g_pGameRules', 'TerrorNavMesh': 'TheNavMesh', 'L4DD::ScriptVM': 'g_pScriptVM'}
OBJECTS = {'ammoDef': 'ammoDef', 'ServerAddr': 'sv', 'WeaponInfoDatabase': 'WeaponInfoDatabase',
	'MeleeWeaponInfoStore': 'CMeleeWeaponInfoStore', 'TheNavAreas': 'TheNavAreas', 'gEntList': 'gEntList',
	'CDirector::ForceNextStage': 'ForceNextStage',
	'CDirector::ForceNextStage::Address': 'ForceNextStage',
	'CTerrorPlayer::CanBecomeGhost::Address': 'g_PreserveGhostTime',
	'CTerrorPlayer::RoundRespawn::Address': 'g_PreserveCheckpointStats', 'VanillaModeAddress': 'g_AddonPolicy'}


def pointer_layouts(index, lib):
	# The concrete server class includes template and multiple-inheritance bases.
	# Never widen an ambiguous union field or a slot shared with a scalar in another TU.
	layouts = {}

	def visit(owner):
		if owner not in layouts:
			fields = set(index.get((lib, 'fields', owner), ()))
			entity = owner == 'CBaseEntity'
			for delta, base in index.get((lib, 'bases', owner), ()):
				inherited, is_entity = visit(base)
				entity |= is_entity
				fields.update((offset + delta, kind) for offset, kind in inherited)
			layouts[owner] = fields, entity
		return layouts[owner]

	for module, kind, owner in index:
		if module == lib and kind in ('bases', 'fields'):
			visit(owner)
	for module, kind, key in index:
		if module == lib and kind == 'object':
			for owner in index[module, kind, key]:
				visit(owner)
	for owner, (fields, entity) in layouts.items():
		pointers = {offset for offset, kind in fields if kind == 'p'}
		pointers.difference_update(offset for offset, kind in fields if kind != 'p')
		if pointers:
			yield owner, entity, ' '.join(map(str, sorted(pointers)))


def unique(index, *key):
	values = index.get(key, ())
	return next(iter(values)) if len(values) == 1 else None


def layout_fields(index, lib, owner):
	fields = defaultdict(set)
	for name, offset, size, stride, kind, target in index.get((lib, 'members', owner), ()):
		fields[name].add((offset, stride, size // stride, kind, target))
	for offset, name in index.get((lib, 'bases', owner), ()):
		size = unique(index, lib, 'SIZE', name)
		if size:
			fields['@' + name].add((offset, size, 1, 'B', name))
	return fields


def retail_shapes(report):
	# Read only MSVC metadata: complete object locators in .rdata and their
	# class hierarchies. No code bytes, opcode patterns or retail addresses go to Pawn.
	base = Path(os.environ['ProgramFiles(x86)']) / 'Steam/steamapps/common/Left 4 Dead 2'
	image = (base / 'left4dead2/bin/server.dll').read_bytes()
	pe, = struct.unpack_from('<I', image, 60)
	machine, count = struct.unpack_from('<HH', image, pe + 4)
	if machine != 0x14c:
		raise ValueError('Expected retail Win32 server.dll for RTTI')
	preferred, = struct.unpack_from('<I', image, pe + 52)
	optional, = struct.unpack_from('<H', image, pe + 20)
	sections = {}
	for i in range(count):
		header = pe + 24 + optional + 40 * i
		name, start, length, pos = struct.unpack_from('<8s4xIII', image, header)
		sections[name.rstrip(b'\0')] = preferred + start, memoryview(image)[pos:pos + length]
	ro, records = sections[b'.rdata']
	rw, names = sections[b'.data']
	# The MSVC type descriptor starts with the type_info vftable and spare word.
	types = {rw + match.start() - 8: match[1].decode('ascii')
		for match in re.finditer(rb'\.\?A[VU](\w+)@@\x00', names)}
	shapes = defaultdict(set)
	for pos in range(0, len(records) - 19, 4):
		sig, offset, ctor, descriptor, hierarchy = struct.unpack_from('<5I', records, pos)
		if sig or offset or ctor or descriptor not in types or not 0 <= hierarchy - ro <= len(records) - 16:
			continue
		sig, flags, n, bases = struct.unpack_from('<4I', records, hierarchy - ro)
		if sig or flags & 2 or not n or not 0 <= bases - ro <= len(records) - 4 * n:
			continue
		# Base descriptors are a preorder traversal. Skip descendants of each
		# direct nonvirtual base using numContainedBases, not name matching.
		direct = []
		i = 0
		while i < n:
			ptr, = struct.unpack_from('<I', records, bases - ro + 4 * i)
			if not 0 <= ptr - ro <= len(records) - 24:
				break
			parent, children, member, vbptr = struct.unpack_from('<IIii', records, ptr - ro)
			if parent not in types or vbptr != -1:
				break
			if not i:
				if parent != descriptor or children != n - 1:
					break
				i = 1
			else:
				direct.append((types[parent], member))
				i += 1 + children
		if i == n:
			shapes[types[descriptor]].add(tuple(direct))
	report.append(f'Retail Win32 server.dll {hashlib.sha256(image).hexdigest()} RTTI: {len(shapes)} shapes')
	return {k: dict(next(iter(v))) for k, v in shapes.items() if len(v) == 1}


def emit_views(index, keys, report):
	# Keep arrays compact. A record is offset32,offset64,stride32,stride64,count,kind,name,type.
	# Zero count denotes a flexible array; its extent is read from the containing vector.
	owners = set()
	shapes = retail_shapes(report)
	for lib, group, owner in sorted(k for k in index if k[:2] == ('x86', 'SIZE')):
		small = unique(index, lib, group, owner)
		large = unique(index, 'server', group, owner)
		shape = shapes.get(owner)
		# A primary locator and no bases prove the presence of a vptr. A declared
		# field at zero in the header proves its absence. Only shift simple roots.
		prefix = 0
		if shape == {} and not index.get((lib, 'bases', owner)) and 0 in index.get((lib, 'MEM', owner), ()):
			prefix = unique(index, lib, 'WORD', 'pointer')
			report.append(f'RTTI: {owner} adds primary vptr (+{prefix}), no bases')
			# Some TUs omit trailing script state. Only use the common prefix.
			large = min(index.get(('server', group, owner), ()), default=None)
		if not small or not large or any(c in owner for c in '"\\;|'):
			continue
		left, right = (layout_fields(index, module, owner) for module in (lib, 'server'))
		small += prefix
		bases = {name: offset for offset, name in index.get((lib, 'bases', owner), ())}
		if shape is not None and bases != shape and bases.keys() == shape.keys():
			report.append(f'RTTI: {owner} direct bases {bases} -> {shape}')
		else:
			shape = None
		rows = []
		for field in left.keys() & right.keys():
			if len(left[field]) != 1 or len(right[field]) != 1:
				continue
			x, step, count, kind, target = next(iter(left[field]))
			y, width, n, category, native = next(iter(right[field]))
			if (count, kind, target) != (n, category, native) or any(c in target + field for c in '"\\;|'):
				continue
			if y + n * width > large:
				continue
			x += prefix
			if shape and kind == 'B':
				x = shape[target]
				boundary = min((d for d in shape.values() if d > x), default=small)
				step = min(step, boundary - x)
			rows.append((x, y, step, width, count, kind, field, target))
		if not rows:
			continue
		owners.add(owner)
		# SMC has a bounded line buffer. Split at record boundaries, not inside a template name.
		chunks = [f'{small} {large};']
		for record in sorted(rows):
			text = '|'.join(map(str, record)) + ';'
			if len(chunks[-1]) + len(text) > 2048:
				chunks.append('')
			chunks[-1] += text
		for part, text in enumerate(chunks):
			keys[f'layout:{part}:{owner}'] = text
	return owners


def offset32(index, key, entry):
	if key in COMPOSITE:
		base, part, count = COMPOSITE[key]
		x, stride = (unique(index, 'x86', 'M', name) for name in (base, part))
		return None if None in (x, stride) else x + count * stride
	if 'virtual' in entry:
		return unique(index, 'x86', 'V', entry['virtual'])
	return unique(index, 'x86', 'M', entry['member'])


def verify_views(index, data, result, report):
	# Retail facts are assertions for the report only, never translation rules.
	report.append('key\treference Windows\theader x86\tserver x64\tcomparison')

	def compare(key, expected, small, large):
		status = 'unresolved' if small is None else 'match' if str(small) == str(expected) else 'mismatch'
		report.append(f'{key}\t{expected}\t{small}\t{large}\t{status}')

	for key, raw in data['Offsets'].items():
		entry = result['Offsets'].get(key)
		if 'windows' in dict(raw):
			compare(key, dict(raw)['windows'], offset32(index, key, entry) if entry else None,
				(entry['prop'] + '+' + entry['prop_delta'] if 'prop' in entry else entry['windows64']) if entry else None)
	vector = result['Keys']['object:TheNavAreas']
	scope = 'CScriptScopeT<CDefScriptScopeBase>'
	variant = 'CVariantBase<CVariantDefaultAllocator>'
	for key, expected in {
		'CNavArea::m_id': 140, 'CNavAreaCriticalData::m_nwCorner': 4, 'CNavAreaCriticalData::m_seCorner': 16,
		'CNavAreaCriticalData::m_center': 44, 'CNavAreaCriticalData::m_neZ': 36, 'CNavAreaCriticalData::m_swZ': 40,
		'CNavAreaCriticalData::m_connect': 88, 'CNavAreaCriticalData::m_ladder': 104,
		'CNavAreaCriticalData::m_elevator': 132, 'CNavLadder::m_ladderEntity': 56, 'sizeof(NavConnect)': 8,
		vector + '::m_Size': 12, 'sizeof(pointer)': 4, f'sizeof({scope})': 12, variant + '::m_type': 8,
		'CGameTrace::m_pEnt': 76, 'CAmmoDef::m_nAmmoIndex': 4, 'CAmmoDef::m_AmmoType': 8,
		'sizeof(Ammo_t)': 52, 'ConVar::m_pParent': 28, 'ConCommandBase::m_pszName': 12,
		'ConVar::CVValue_t::m_fValue': 44, 'ConVar::CVValue_t::m_nValue': 48,
	}.items():
		def measure(module):
			if key == 'sizeof(pointer)':
				return unique(index, module, 'WORD', 'pointer')
			if key.startswith('sizeof('):
				return unique(index, module, 'M', key)
			owner, field = key.rsplit('::', 1)
			parts = layout_fields(index, module, owner).get(field, ())
			if len(parts) != 1:
				return None
			value = next(iter(parts))[0]
			if owner == 'CNavAreaCriticalData':
				value += unique(index, module, 'M', 'CNavArea::CNavAreaCriticalData')
			if owner == 'ConVar::CVValue_t':
				value += unique(index, module, 'M', 'ConVar::m_Value')
			return value
		compare(key, expected, measure('x86'), measure('server'))


def emit_call_types(index, resolved, owners):
	core = resolved['core.games']['Keys']
	sdk = resolved['sdktools.games']['Keys']
	# These server factories always create the concrete subtype, even where a public
	# getter or global declares just its base. Accept only zero-displacement bases.
	for concrete in ('TerrorNavArea', 'TerrorNavMesh', 'CTerrorWeaponInfo', 'CTerrorGameRules'):
		if concrete in owners:
			for offset, base in index.get(('server', 'bases', concrete), ()):
				if offset == 0 and (0, base) in index.get(('x86', 'bases', concrete), ()):
					core['concrete:' + base] = concrete
	points = set(VIRTUAL)
	for out in resolved.values():
		keys = out['Keys']
		points.update(out['Functions'])
		for key, entry in out['Signatures'].items():
			lib, rva = entry['library'], int(entry['windows64'][4:], 16)
			shape = unique(index, lib, 'shape', ('ABI', rva, entry['symbol']))
			shared = unique(index, lib, 'result', rva)
			if shared and shared.startswith('*'):
				sdk[f'return:{lib}:{rva:x}'] = shared[1:]
			result = shape.split('|')[0] if shape else shared
			if result and result.startswith('*'):
				keys['return:1:' + key] = result[1:]
		for key, entry in out['Addresses'].items():
			target = keys.get('return:1:' + entry['signature'])
			if target:
				keys['return:2:' + key] = target
		for key, entry in out['Offsets'].items():
			if 'virtual' in entry:
				name = entry['virtual'].split('/')[0].removesuffix('(char*)')
				shape = unique(index, 'server', 'shape', ('VABI', int(entry['windows64']), name))
				if shape and shape.startswith('*'):
					keys['return:0:' + key] = shape.split('|')[0][1:]
			else:
				# Core C++ callers always get native offsets. Pawn sees one coordinate system.
				name = COMPOSITE[key][0] if key in COMPOSITE else entry['member']
				if name.rsplit('::', 1)[0] in owners:
					small = offset32(index, key, entry)
					if small is not None:
						keys['view:' + key] = str(small)
	# The named registry can carry a receiver explicitly as argument one. Key by
	# arity as well as name, so the presence of that receiver never shifts fields.
	points.update(name for lib, kind, name in index if lib == 'server' and kind == 'R'
		and '::' in name and name.split('::')[0] in owners)
	for point in sorted(points):
		if point in VIRTUAL:
			name = VIRTUAL[point]
			slot = unique(index, 'server', 'V', name)
			proto = ('VABI', slot, name.split('/')[0].removesuffix('(char*)'))
		else:
			proto = ('ABI', unique(index, 'server', 'R', point), point)
		shape = unique(index, 'server', 'shape', proto)
		if not shape:
			continue
		args = shape.split('|')[1:]
		if not any(t.startswith('*') and t[1:] in owners for t in args):
			continue
		for params in (args, ['*' + point.split('::')[0], *args]):
			for i, target in enumerate(params, 1):
				if target.startswith('*') and target[1:] in owners:
					core[f'argument:{point}:{len(params)}:{i}'] = target[1:]


def prototype(index, lib, kind, value, name):
	# Resolve by name as well as RVA: identical-code folding can merge unrelated signatures.
	types = index.get((lib, 'prototype', (kind, value, name)), set())
	if not types and kind == 'ABI':
		types = index.get((lib, 'rva-type', value), set())
	return next(iter(types)) if len(types) == 1 else None


def resolve(data, index, ids, sdktools):
	# Address-only consumers save and restore bytes, not MemoryPatch handles.
	# Replace their Win32 site descriptions with exact, allowlisted data tokens.
	zone_sites = {
		'SaferoomCheck_Sig': ('CTerrorPlayer::UpdateZombieFrustration',),
		'CCarProp::InputSurvivorStandingOnCar': ('CCarProp::InputSurvivorStandingOnCar',),
		'ProcessClientInfo': ('CBaseClient::ProcessClientInfo',),
		'bIsDominator': ('CTerrorPlayer::IsClassOverLimit', 'CTerrorPlayer::IsClassOverLimit::bIsDominator'),
	}
	for n in range(1, 25):
		key = f'SpamPatch_Sig{n}'
		zone_sites[key] = (key,)
	for key in zone_sites:
		if key not in data['Addresses']:
			continue
		data['Keys']['data:' + key] = 'zone:1'
		del data['Addresses'][key]
		for site in zone_sites[key]:
			data['Signatures'].pop(site, None)
	zone_offsets = {
		'UpdateZombieFrustration_SaferoomCheck': 0,
		'InputSurvivorStandingOnCar_Offset': 0,
		'InputSurvivorStandingOnCar_Byte': 0x74,
		'InputSurvivorStandingOnCar_Count': 1,
		'hltv_write': 0,
	}
	if 'data:ProcessClientInfo' in data['Keys']:
		zone_offsets['Platform'] = 1
	# These functions are used only by named hooks and may be entirely inlined.
	for target in ('CCommandBuffer::InsertCommand', 'CDirectorScriptedEventManager::UpdateScriptedTankStage',
		'CBaseProp::CalculateBlockLOS', 'CTongue::UpdateBend'):
		if any(dict(info).get('signature') == target for info in data['Functions'].values()):
			data['Signatures'].pop(target, None)
			data['Keys']['function:' + target] = target

	result = defaultdict(dict)
	result['Build'].update(ids)
	result['Build'].setdefault('engine_ds', 'not staged')
	missing = result['Missing']

	def lookup(lib, kind, name):
		values = index.get((lib, kind, name), set())
		if len(values) != 1:
			return None
		if lib == 'engine' and 'engine_ds' in ids and index.get(('engine_ds', kind, name)) != values:
			raise ValueError(f'Listen and dedicated layouts differ for {name}')
		return next(iter(values))

	def signature(key, lib):
		name = ALIASES.get(key, key)
		rva = lookup(lib, 'R', name)
		if rva is not None:
			result['Signatures'][key] = {'library': lib, 'windows64': f'rva:{rva:x}', 'symbol': name}
			abi = prototype(index, lib, 'ABI', rva, name)
			if abi:
				result['Keys']['abi:1:' + key] = abi
			return True
		return False

	for key, meta in data['Signatures'].items():
		if not signature(key, dict(meta).get('library', 'server')):
			missing['Signatures/' + key] = ALIASES.get(key, key)
	if 'VanillaModeAddress' in data['Addresses']:
		for flag in ('g_PreserveGhostTime', 'g_PreserveCheckpointStats'):
			signature(flag, 'server')
		signature('g_AddonPolicy', 'engine')
	for key in data['Offsets']:
		name = VIRTUAL.get(key, MEMBER.get(key, key.replace('->', '::')))
		engine = name.startswith(('IServer::', 'CBaseServer::', 'CBaseClient::', 'IVEngineServer::'))
		lib = 'engine' if engine else 'server'
		kind = 'V' if key in VIRTUAL or key in ('CBaseEntity::AcceptInput', 'CBaseGrenade::Detonate',
			'CAmmoDef::MaxCarry') or key.startswith(('IVEngineServer::', 'IPhysicsObject::')) else 'M'
		if name.startswith('CTerrorGameRules::m_'):
			# The embedded Steam callback has different pointer-to-member sizes across
			# TUs. Anchor the score block in the live send table; every PDB variant
			# must agree on the relative displacement, never pick an absolute offset.
			prop = 'm_iCampaignScore'
			anchor = 'CTerrorGameRules::' + prop
			fields = index[lib, 'M', name]
			anchors = index[lib, 'M', anchor]
			if not fields or not anchors:
				raise ValueError(f'Missing rules field {name} or {anchor}')
			delta = min(fields) - min(anchors)
			if fields != {offset + delta for offset in anchors}:
				raise ValueError(f'Inconsistent rules displacement for {name}')
			result['Offsets'][key] = {'class': 'CTerrorGameRulesProxy', 'prop': prop,
				'prop_delta': str(delta), 'member': name}
			continue
		if key in zone_offsets:
			value = zone_offsets[key]
			name = 'Zone data'
		elif key in COMPOSITE:
			base, part, count = COMPOSITE[key]
			offset, stride = lookup(lib, 'M', base), lookup(lib, 'M', part)
			value = None if None in (offset, stride) else offset + count * stride
			name = f'{base} + {count} * {part}'
		elif key == 'OS':
			# Select the direct named-symbol path, never the Win32 push/string scan.
			value = int('VanillaModeAddress' in data['Addresses'] or 'direct-factories' in data['Keys'])
		elif key == 'sizeof(CUserCmd)':
			# The legacy calculation advances from the end of m_hViewModel to m_pCurrentCommand.
			# Include alignment before the embedded command as well as its x64 size.
			base = lookup(lib, 'M', 'CBasePlayer::m_hViewModel')
			current = lookup(lib, 'M', 'CBasePlayer::m_pCurrentCommand')
			value = None if None in (base, current) else current - base - 8
			name = 'CBasePlayer::m_pCurrentCommand - end(m_hViewModel)'
		elif key == 'early_exit_percent__opcode_size':
			# Data slot for the get-up MemoryBlock token in the SourceScramble shadow.
			value = 3
		elif key == 'CEscapeRoute::m_nMainPathAreaCount':
			name = 'CEscapeRoute::m_pluginCount'
			value = lookup(lib, 'M', name)
		elif key in PATCH_KEYS:
			# The plugin saves, sets and restores one initially clear data flag, not instructions.
			value = int(key.endswith('::Count'))
			name = 'policy flag'
		elif key in ('VanillaModeOffset', 'AddonEclipse1', 'AddonEclipse2'):
			value = int(key == 'AddonEclipse2')
			name = 'g_AddonPolicy' if key == 'VanillaModeOffset' else 'CAddonDecision'
		else:
			value = lookup(lib, kind, name)
		if value is None:
			missing['Offsets/' + key] = name
		else:
			# Timer operations in Pawn index past a four-byte vptr. Bias the base
			# by the actual displacement of the first float, not the object size.
			if key.startswith(('L4D2CountdownTimer_', 'L4D2IntervalTimer_')) or key in (
				'CDirectorScriptedEventManager->m_PostMobDelayTimer', 'CDirector::m_mapDurationTimer',
				'CTerrorPlayer->m_tongueDragDamageTimer', 'CInferno->m_activeTimer', 'MobSpawnTimer',
				'OnBeginRoundSetupTime', 'OvertimeGraceTimer', 'InvulnerabilityTimer', 'm_rescueCheckTimer'):
				value += lookup(lib, 'M', 'CountdownTimer::m_duration') - 4
			result['Offsets'][key] = {'windows64': str(value), 'virtual' if kind == 'V' else 'member': name}
			if kind == 'V':
				method = name.split('/')[0].removesuffix('(char*)')
				abi = prototype(index, lib, 'VABI', value, method)
				if abi:
					result['Keys']['abi:0:' + key] = abi
	addresses = dict(data['Addresses'])
	if sdktools:
		# SDKCall receivers are evaluated at call time (notably after map change).
		for key in ('EngineAddr', 'gEntList', 'g_pGameRules', 'CBaseEntity::GetMaxHealth'):
			if not signature(key, 'server'):
				missing['Signatures/' + key] = key
		addresses.update(dict.fromkeys(('GameRules', 'EngineAddr', 'gEntList', 'ServerAddr')))
	for key in addresses:
		target = POINTERS.get(key, OBJECTS.get(key))
		if key in ('s_landmarkName', 's_landmarkPosition', 'CDirector::m_isTransitioning'):
			signature(key, 'server')
			target = key
		elif key == 'lagcompensation':
			# MSVC compiles the virtual overrides against the secondary interface subobject.
			# The exported pointer already includes the adjustment; the concrete global does not.
			signature(target, 'server')
		# A plain signature reference names the function itself, not a retail instruction operand.
		if not target and not sdktools:
			fields = dict(data['Addresses'][key])
			if fields.keys() == {'signature'}:
				target = fields['signature']
		if key == 'ServerAddr':
			signature('sv', 'engine')
		if target not in result['Signatures']:
			missing['Addresses/' + key] = target or key
			result['Keys']['unresolved-address:' + key] = target or key
		else:
			result['Addresses'][key] = {'signature': target}
			if key in POINTERS:
				result['Addresses'][key]['read'] = '0'
			abi = result['Keys'].get('abi:1:' + target)
			if abi:
				result['Keys']['abi:2:' + key] = abi
			entry = result['Signatures'][target]
			owners = index.get((entry['library'], 'object', (entry['symbol'], int(key in POINTERS))), set())
			if len(owners) == 1:
				result['Keys']['object:' + key] = next(iter(owners))
	for key, offset in result['Offsets'].items():
		if 'virtual' in offset:
			result['Keys']['virtual:' + key] = key if '::' in key else offset['virtual'].split('/')[0]
			if key == 'CBaseAbility::ActivateAbility':
				result['Keys']['virtual:' + key] = 'CLunge::ActivateAbility'
	for key, signature_info in result['Signatures'].items():
		if key in ('Vocalize', 'CThrow::ActivateAbililty'):
			result['Keys']['function:' + key] = 'OnVocalize' if key == 'Vocalize' else key
	for key, meta in data['Functions'].items():
		info = dict(meta)
		target = info.get('signature', info.get('offset'))
		if 'signature' in info and (data.get('MemPatches') or 'function:' + target in data['Keys']):
			# Functions used by patch consumers bind to named dispatch, including inlined methods.
			result['Functions'][key] = meta
		elif target not in result['Signatures' if 'signature' in info else 'Offsets']:
			missing['Functions/' + key] = target or key
		else:
			result['Functions'][key] = meta
	for key, value in data['Keys'].items():
		if isinstance(value, list):
			value = dict(value).get('windows64')
		if value is None or r'\x' in value:
			missing['Keys/' + key] = 'no x64 metadata'
		else:
			result['Keys'][key] = value
	return result


def smc(items, depth=0):
	indent = '\t' * depth
	for key, value in (items.items() if isinstance(items, dict) else items):
		if isinstance(value, str):
			yield f'{indent}"{key}"\t"{value}"'
		else:
			yield f'{indent}"{key}"'
			yield indent + '{'
			yield from smc(value, depth + 1)
			yield indent + '}'


def entity_layouts(keys, index):
	# Only these fields are reached from a sendprop plus a literal displacement. Resolve
	# the anchor and destination independently for this build, including timer padding.
	def offset(name):
		value, = index['server', 'M', name]
		return value

	def relative(owner, anchor, delta, target, timer=None):
		base = offset(anchor) + delta
		actual = offset(target)
		if not timer:
			keys[f'entity-field:{owner}:{base}'] = str(actual)
			return
		if timer == 'CountdownTimer':
			keys[f'field:{owner}:{base + 4}'] = str(actual + offset('CountdownTimer::m_duration'))
			base += 4
		keys[f'field:{owner}:{base + 4}'] = str(actual + offset(timer + '::m_timestamp'))

	relative('CThrow', 'CBaseAbility::m_hasBeenUsed', 28, 'CThrow::m_bNeedToInitializeTimers')
	relative('CLunge', 'CLunge::m_isLunging', 16, 'CLunge::m_didLungeIntoPlayer')
	relative('CThrow', 'CBaseAbility::m_hasBeenUsed', 4, 'CThrow::m_activeTimer', 'CountdownTimer')
	relative('CTankRock', 'CBaseCSGrenadeProjectile::m_vInitialVelocity', 36, 'CTankRock::m_growLifetime',
		'IntervalTimer')
	relative('CTerrorPlayer', 'CTerrorPlayer::m_customAbility', 164, 'CTerrorPlayer::m_lastMeleeTimer', 'IntervalTimer')
	relative('CTerrorPlayer', 'CTerrorPlayer::m_frustration', 4, 'CTerrorPlayer::m_frustrationTimer', 'CountdownTimer')
	legacy = offset('CTerrorPlayer::m_knockdownTimer') + 40
	actual = offset('CTerrorPlayer::m_physicsDamageSupressionTimer') + offset('CountdownTimer::m_timestamp')
	keys[f'entity-field:CTerrorPlayer:{legacy}'] = str(actual)
	for owner in ('CPainPills', 'CAdrenaline'):
		relative(owner, 'CTerrorWeapon::m_nUpgradedPrimaryAmmoLoaded', 16, 'CTerrorWeapon::m_dropTimer', 'CountdownTimer')


def generate(game, fork, dest, zonemod=False):
	CACHE.mkdir(parents=True, exist_ok=True)
	with tempfile.TemporaryDirectory(dir=CACHE) as build:
		index, ids = symbols(game, Path(build))
	inputs = dict(hooks())
	# The actions include accepts Win32 EHANDLE offsets. Resolve their named fields in this build.
	inputs['actions.games'] = defaultdict(dict, Offsets={key: [] for key in MEMBER if '::handle:' in key})
	report = [f'SilvDev/Left4DHooks {REF} sha256 {SHA256}', str(ids)]
	for path, pin in plugin_files(zonemod=zonemod):
		inputs[path.stem] = games(path.read_text('utf-8-sig'))
		data = inputs[path.stem]
		# x86-only switch tables have no x64 equivalent. Keep the portable named signatures instead.
		for key, meta in list(data['Addresses'].items()):
			if dict(meta).keys() != {'windows'}:
				continue
			target = dict(dict(meta)['windows']).get('signature')
			if target and dict(data['Signatures'][target]).keys() == {'library', 'windows'}:
				# The fallback path shares its OS selector with the older game.
				data['Keys']['optional-address:' + key] = 'windows'
				data['Keys']['direct-factories'] = '1'
				data['Offsets']['OS'] = []
				del data['Addresses'][key]
				del data['Signatures'][target]
		if data.get('MemPatches'):
			# A named hook or switch needs no entry RVA. Keep SDKCall signatures and
			# ordinary address dependencies, not the patch sites' retail signatures.
			targets = {dict(item).get('signature') for group in ('MemPatches', 'Functions')
				for item in data[group].values()}
			keep = {dict(item).get('signature') for item in data['Addresses'].values()}
			for key in targets - keep:
				data['Signatures'].pop(key, None)
			# The legacy Windows indirection reads a data cell with tag 1, never a function pointer.
			key = 'CTraceFilterSimple::SetPassEntity'
			if key in data['Addresses']:
				data['Keys']['data:' + key] = 'pass-entity:1'
				del data['Addresses'][key]
		report.append(pin)
	report.append('Unique keys after master and game filters; Functions count targets, not wired hooks.')
	for name in ('core.games', 'sdktools.games', 'sdkhooks.games', 'sm-l4d2.games'):
		folder = fork / 'gamedata' / name
		if name == 'sm-l4d2.games' and not folder.exists() and not Path(str(folder) + '.txt').exists():
			report.append(f'{name}: absent from SourceMod input; no denominator')
			continue
		inputs[name] = source(folder)
	resolved = {name: resolve(data, index, ids, name == 'sdktools.games') for name, data in inputs.items()}
	views = emit_views(index, resolved['core.games']['Keys'], report)
	report.append(f'Paired x86/x64 layouts: {len(views)}')
	emit_call_types(index, resolved, views)
	verify_views(index, inputs['left4dhooks.l4d2'], resolved['left4dhooks.l4d2'], report)
	objects = {owner for out in resolved.values() for key, owner in out['Keys'].items()
		if key.startswith('object:')}
	for lib in ('engine', 'server'):
		for owner, entity, offsets in pointer_layouts(index, lib):
			if owner in objects or (lib == 'server' and (entity or owner.isidentifier())):
				resolved['core.games']['Keys']['pointer-fields:' + owner] = offsets
	# Interfaces returned by the common-infected bot have concrete storage. Preserve
	# the legacy script's two byte displacements, not the layout of the 32-bit object.
	if zonemod:
		entity_layouts(resolved['core.games']['Keys'], index)
		for method, owner in (('GetBodyInterface', 'ZombieBotBody'), ('GetLocomotionInterface', 'ZombieBotLocomotion')):
			resolved['sdktools.games']['Keys']['owner:INextBot::' + method] = owner
		for legacy, member in ((80, 'm_animActivity'), (84, 'm_activityFlags')):
			offset, = index['server', 'M', 'ZombieBotBody::' + member]
			resolved['core.games']['Keys'][f'field:ZombieBotBody:{legacy}'] = str(offset)
	# Explicit addresses and SetVirtual carry no key. Include implementations matching
	# the configured virtuals, but only when the PDB gives the RVA a unique ABI.
	virtuals = defaultdict(set)
	for out in resolved.values():
		for key, entry in out['Offsets'].items():
			if 'virtual' in entry and (abi := out['Keys'].get('abi:0:' + key)):
				method = entry['virtual'].split('/')[0].rsplit('::', 1)[-1]
				virtuals[method].add(abi)
		for key, entry in out['Signatures'].items():
			lib = entry['library']
			rva = int(entry['windows64'][4:], 16)
			types = index.get((lib, 'rva-type', rva), set())
			if len(types) == 1:
				resolved['sdktools.games']['Keys'][f'abi:{lib}:{rva:x}'] = next(iter(types)) + ' ' + key
	for (lib, kind, name), addresses in index.items():
		if lib not in ('server', 'engine') or kind != 'ABI' or '::' not in name:
			continue
		method = name.rsplit('::', 1)[-1]
		if method not in virtuals:
			continue
		for rva in addresses:
			types = index[lib, 'rva-type', rva]
			if len(types) == 1:
				abi = next(iter(types))
				if abi in virtuals[method]:
					keys = resolved['sdktools.games']['Keys']
					keys.setdefault(f'abi:{lib}:{rva:x}', abi + ' ' + name)
					result = unique(index, lib, 'result', rva)
					if result and result.startswith('*'):
						keys[f'return:{lib}:{rva:x}'] = result[1:]
	for name, data in inputs.items():
		out = resolved[name]
		# No retail opcodes in generated gamedata; keep the named switch contract.
		for key in data.get('MemPatches', {}):
			out['MemPatches'][key] = {'switch': key}
		total = sum(len(entries) for entries in data.values())
		missing = sum(len(entries.keys() - out[group].keys()) for group, entries in data.items())
		report.append(f'{name}: {total - missing} resolved / {missing} missing')
		for group, entries in data.items():
			if entries:
				lost = sorted(set(entries) - out[group].keys())
				report.append(f'  {group}: {len(entries)-len(lost)} / {len(lost)}')
				for key in lost:
					symbol = ALIASES.get(key, key)
					inlined = any((lib, 'I', symbol) in index for lib in ids)
					note = ' [inlined; no unique callable address]' if inlined else ''
					report.append(f'    {key}{note}')
		for key in out['Signatures']:
			if key not in data['Addresses']:
				out['Addresses'].setdefault(key, {'signature': key})
		path = dest / (name + '.txt')
		if (fork / 'gamedata' / name).is_dir():
			path = dest / name / 'windows64.txt'
			path.parent.mkdir(parents=True, exist_ok=True)
			master = '\n'.join(smc({'Game Master': {path.name: {}}}))
			(path.parent / 'master.games.txt').write_text(master + '\n', encoding='utf-8')
		credit = '// Generated from our PDBs.'
		if zonemod and name in ('left4dhooks.l4d2', 'lux_library'):
			credit += f' {ZONE_INPUTS[0][0]} {ZONE_INPUTS[0][1]}, Silvers and Psyk0tik.'
		elif name.startswith('left4dhooks'):
			credit += f' Left4DHooks {REF}, Silvers and Psyk0tik.'
		path.parent.mkdir(parents=True, exist_ok=True)
		path.write_text(credit + '\n' + '\n'.join(smc({'Games': {'left4slop2': out}})) + '\n', encoding='utf-8')
	text = '\n'.join(report) + '\n'
	(dest / 'windows64-report.txt').write_text(text, encoding='utf-8')
	print(text, end='')


if __name__ == '__main__':
	parser = argparse.ArgumentParser()
	parser.add_argument('--game', type=Path, required=True)
	parser.add_argument('--fork', type=Path, default=WORKSPACE.parent / 'sourcemod-left4slop2')
	args = parser.parse_args()
	generate(args.game.resolve(), args.fork, args.game / 'left4slop2/addons/sourcemod/gamedata')
