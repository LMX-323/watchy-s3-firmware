#!/usr/bin/env python3
"""Prepare a reproducible daily-only stage and optionally compile app0; never flash.

Inputs are local/pinned. No network actions, device access, or experimental flags. Native steps require a verified local configuration.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parent
BASE_SHA = '08241ef49f601ea4cc0a2391d6d15619fbad943cd60c886402e15d971401a372'
FQBN = 'esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio'
PINS = {'mite': 'c133347aef9448abefb2ef005d660e6592de02c3', 'gfx': 'd4720987895bc49bdb38beb9d3e288de8bd59078'}

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def run(cmd):
    subprocess.run([str(a) for a in cmd], check=True, env={**os.environ, 'PYTHONDONTWRITEBYTECODE':'1'})

def output(cmd):
    return subprocess.check_output([str(a) for a in cmd], text=True).strip()

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--mite', required=True, type=Path)
    p.add_argument('--gfx', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path, help='new ASCII path, no spaces')
    p.add_argument('--arduino-cli', type=Path, help='optional installed CLI 1.3.1; requires installed core 3.3.5')
    p.add_argument('--native422-blob', type=Path, help='optional verified local BMA422 config; never publish the blob')
    p.add_argument('--config-file', type=Path, help='optional CLI configuration file')
    args = p.parse_args()
    work = args.work.resolve()
    if work.exists() or not str(work).isascii() or any(c.isspace() for c in str(work)):
        p.error('work must be a new ASCII path without spaces')
    if args.config_file and not args.arduino_cli:
        p.error('--config-file requires --arduino-cli')
    archive = ROOT.parent/'Watchy-S3-v011-full.zip'
    if sha(archive) != BASE_SHA:
        raise SystemExit('Pinned base archive hash mismatch')
    for key, pin in PINS.items():
        repo = getattr(args, key).resolve()
        if output(['git','-C',repo,'rev-parse','HEAD']) != pin:
            raise SystemExit(f'{key} is not at the pinned commit')
        if output(['git','-C',repo,'status','--porcelain','--untracked-files=no']):
            raise SystemExit(f'{key} has tracked changes')
    work.mkdir(parents=True)
    inputs = work/'inputs'
    with ZipFile(archive) as z:
        # Only the exact SHA-checked project archive; reject paths leaving its base tree.
        for member in z.infolist():
            path = Path(member.filename)
            if path.is_absolute() or '..' in path.parts or not path.parts or path.parts[0] != 'watchy-firmware':
                raise SystemExit('Unexpected archive member')
        z.extractall(inputs)
    stage = work/'stage'
    cmd=[sys.executable,ROOT/'stage_v013.py','--base',inputs/'watchy-firmware','--mite',args.mite.resolve(),'--gfx',args.gfx.resolve(),'--work',stage,'--daily','--ebook']
    if args.native422_blob: cmd+=['--native422-blob',args.native422_blob.resolve()]
    run(cmd)
    run([sys.executable,ROOT/'tests/check_daily_release.py',stage])
    # Hash only reproducible file contents, not machine-specific absolute compiler include paths.
    files = {str(f.relative_to(stage).as_posix()):sha(f) for subtree in ('Zhiyu','dep_src')
             for f in sorted((stage/subtree).rglob('*')) if f.is_file()}
    manifest = {'profile':'daily', 'ebook':True, 'native422':bool(args.native422_blob), 'base_sha256':BASE_SHA, 'dependency_commits':PINS,
                'source_commit':output(['git','-C',ROOT,'rev-parse','HEAD']), 'fqbn':FQBN,
                'files':files, 'app0_offset':'0x10000', 'app0_capacity_bytes':0x300000}
    manifest_path = work/'daily-manifest.json'
    manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True)+'\n')
    if args.arduino_cli:
        cli = [str(args.arduino_cli.resolve())]
        if args.config_file: cli += ['--config-file',str(args.config_file.resolve())]
        if 'Version: 1.3.1' not in output(cli+['version']):
            raise SystemExit('Expected Arduino CLI 1.3.1')
        if not any(line.split()[:2]==['esp32:esp32','3.3.5'] for line in output(cli+['core','list']).splitlines()):
            raise SystemExit('Expected installed ESP32 core 3.3.5')
        flags=(stage/'include_flags.txt').read_text().strip()
        link=(stage/'link_flags.txt').read_text().strip()
        out=work/'compiled'
        (stage/'Zhiyu'/'build'/'esp32.esp32.esp32s3').mkdir(parents=True,exist_ok=True)
        run(cli+['compile','--fqbn',FQBN,'--build-property',f'compiler.cpp.extra_flags={flags}',
             '--build-property',f'compiler.c.extra_flags={flags}','--build-property',f'compiler.c.elf.extra_flags={link}',
             '--build-property',f'compiler.c.extra_flags={flags}', '--output-dir',str(out),str(stage/'Zhiyu')])
        app=out/'Zhiyu.ino.bin'
        if not 0<app.stat().st_size<=0x300000 or app.read_bytes()[0]!=0xe9:
            raise SystemExit('Unexpected app-only artifact')
        manifest['application']={'file':str(app.relative_to(work)),'size_bytes':app.stat().st_size,'sha256':sha(app)}
        manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+'\n')
        print('App-only candidate:',app,manifest['application'])
    print('Daily manifest:',manifest_path,'; no device actions')

if __name__=='__main__': main()
