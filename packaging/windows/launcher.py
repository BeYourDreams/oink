#!/usr/bin/env python3
"""Compile a UAC-elevated setup EXE that embeds and launches the release MSI."""
import json
from pathlib import Path
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'build-support'))
from identity import IDENTITY, artifact_stem
from provenance import digest

SOURCE = Path(__file__).resolve().parent
ROOT = SOURCE.parents[1]

def build(output, msi, version, build_number=None):
    """Return the path to the generated -Setup.exe (MSVC x64, /MT, UAC admin)."""
    if not shutil.which('cl.exe'):
        raise RuntimeError('MSVC x64 build tools are required for the setup EXE')
    msi = Path(msi).resolve()
    output = Path(output).resolve()
    name = artifact_stem(version, 'windows', 'x64') + '-Setup.exe'
    msi_name = artifact_stem(version, 'windows', 'x64') + '.msi'
    if msi.name != msi_name or not msi.is_file():
        raise RuntimeError('launcher requires the exact release-named MSI: ' + msi_name)
    config = output / 'launcher-config.h'
    config.write_text('#pragma once\n'
                      f'#define OINK_MSI_NAME L{json.dumps(msi_name)}\n', encoding='utf-8')
    manifest = output / 'launcher.manifest'
    manifest.write_text(f'''<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <assemblyIdentity version="{version}.0" processorArchitecture="amd64" name="{IDENTITY['name']}.Setup" type="win32"/>
  <trustInfo xmlns="urn:schemas-microsoft-com:asm.v3">
    <security>
      <requestedPrivileges>
        <requestedExecutionLevel level="requireAdministrator" uiAccess="false"/>
      </requestedPrivileges>
    </security>
  </trustInfo>
</assembly>
''', encoding='utf-8')
    resource = output / 'Launcher.rc'
    resource.write_text('1 ICON "' + str(ROOT / 'apps/oink/src-tauri/icons/icon.ico').replace('\\', '\\\\') + '"\n'
                        '1 24 "' + str(manifest).replace('\\', '\\\\') + '"\n'
                        '1 RCDATA "' + str(msi).replace('\\', '\\\\') + '"\n', encoding='utf-8')
    res = output / 'Launcher.res'
    obj = output / 'Launcher.obj'
    exe = output / name
    subprocess.run(['rc.exe', '/nologo', f'/fo{res}', str(resource)], check=True)
    subprocess.run(['cl.exe', '/nologo', '/Z7', '/experimental:deterministic',
                    f'/pathmap:{ROOT}=oink', '/EHsc', '/std:c++17', '/W4', '/WX', '/MT',
                    '/DUNICODE', '/D_UNICODE', f'/I{output}', str(SOURCE / 'Launcher.c'),
                    str(res), f'/Fo{obj}', '/link', f'/OUT:{exe}', 'user32.lib'], check=True)
    info = dict(name=name, size=exe.stat().st_size, sha256=digest(exe))
    (output / 'launcher.json').write_text(json.dumps(info, indent=2) + '\n', encoding='utf-8')
    return exe
