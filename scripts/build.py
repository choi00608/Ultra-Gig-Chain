#!/usr/bin/env python3
"""Reproducible Universal build. Installation is a separate --install operation."""
import argparse, hashlib, os, pathlib, shutil, subprocess, tarfile, urllib.request
ROOT = pathlib.Path(__file__).resolve().parents[1]
JUCE_SHA256 = 'd92207f51ba728d3d195b6d5e93ecd049717a915fc250ff6844c32ea7272315a'
p = argparse.ArgumentParser()
p.add_argument('--cmake', default=shutil.which('cmake'))
p.add_argument('--jobs', default='6')
p.add_argument('--install', action='store_true')
p.add_argument('--verify-only', action='store_true')
p.add_argument('--format', choices=['AU', 'VST3', 'Standalone'], help='Limit bundle verification and installation to one format')
a = p.parse_args()
def run(*args): subprocess.run(args, cwd=ROOT, check=True)
if not a.verify_only:
 if not a.cmake: p.error('Install CMake 3.22+ or pass --cmake /path/to/cmake')
 if not (ROOT / 'vendor/JUCE-9.0.5/CMakeLists.txt').exists():
  archive = ROOT / 'vendor/juce-9.0.5.tar.gz'; archive.parent.mkdir(exist_ok=True)
  urllib.request.urlretrieve('https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.5.tar.gz', archive)
  if hashlib.sha256(archive.read_bytes()).hexdigest() != JUCE_SHA256: raise RuntimeError('JUCE checksum mismatch')
  with tarfile.open(archive) as tf: tf.extractall(ROOT / 'vendor', filter='data')
 run(a.cmake, '-S', '.', '-B', 'build', '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64', '-DCMAKE_OSX_DEPLOYMENT_TARGET=12.0')
 run(a.cmake, '--build', 'build', '--config', 'Release', '-j', a.jobs)
 run(str(ROOT/'build/UGCChecks_artefacts/Release/UGCChecks'), str(ROOT))
juce = ROOT/'vendor/JUCE-9.0.5'
eigen = ROOT/'vendor/eigen-bc3b39870ecb690a623a3f49149a358b95c5781d'
notices = {
 'LICENSE': ROOT/'LICENSE',
 'THIRD_PARTY_NOTICES.md': ROOT/'THIRD_PARTY_NOTICES.md',
 'THIRD-PARTY-LICENSES.txt': ROOT/'packaging/licenses/THIRD-PARTY-LICENSES.txt',
 'AGPL-3.0.txt': ROOT/'packaging/licenses/AGPL-3.0.txt',
 'JUCE-LICENSE.md': juce/'LICENSE.md',
 'JUCE.spdx.json': juce/'JUCE.spdx.json',
 'Eigen-MPL2.txt': eigen/'COPYING.MPL2',
 'Eigen-BSD.txt': eigen/'COPYING.BSD',
}
base = ROOT/'build/UltraGigChain_artefacts/Release'
products = [('AU','Ultra Gig Chain.component',pathlib.Path.home()/'Library/Audio/Plug-Ins/Components'),('VST3','Ultra Gig Chain.vst3',pathlib.Path.home()/'Library/Audio/Plug-Ins/VST3'),('Standalone','Ultra Gig Chain.app',pathlib.Path.home()/'Applications')]
for folder,bundle,destination in products:
 if a.format and a.format != folder: continue
 source=base/folder/bundle
 executable=source/'Contents/MacOS/Ultra Gig Chain'
 inputs=list((ROOT/'cmake').glob('*.cmake'))+list((ROOT/'Source').glob('*.cpp'))+list((ROOT/'Source').glob('*.h'))+list((ROOT/'presets').glob('OJD *.ugcp'))+[ROOT/'CMakeLists.txt',ROOT/'THIRD_PARTY_NOTICES.md']
 if any(item.stat().st_mtime>executable.stat().st_mtime for item in inputs):
  raise RuntimeError('Source is newer than the bundle. Rebuild before verification/install.')
 for notice, original in notices.items():
  bundled = source/'Contents/Resources'/notice
  expected = original.read_bytes()
  if notice == 'THIRD_PARTY_NOTICES.md':
   expected = expected.replace(b'](packaging/licenses/', b'](')
  if not bundled.is_file() or not expected or bundled.read_bytes() != expected:
   raise RuntimeError(f'{folder}: missing or outdated {notice}. Rebuild before verification/install.')
 for architecture in ('arm64','x86_64'):
  run('lipo',str(source/'Contents/MacOS/Ultra Gig Chain'),'-verify_arch',architecture)
 run('codesign','--verify','--deep','--strict',str(source))
 if a.install:
  destination.mkdir(parents=True,exist_ok=True)
  target=destination/bundle
  if target.exists():
   backup=destination/(bundle+'.previous')
   if backup.exists(): shutil.rmtree(backup)
   target.rename(backup)
  shutil.copytree(source,target)
  # A copied directory can retain an old mtime and leave AudioComponentRegistrar metadata stale.
  os.utime(target,None)
 print(source)
