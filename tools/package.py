"""Check the ESP32-S3 release layout and assemble a local archive. No serial access."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zipfile

root=Path(__file__).resolve().parents[1]
project=root/'firmware'
release=root/'release'
VERSION = "2.5.0"
def filename(component, extension="zip"):
    return f"CubeOS-{component}-v{VERSION}.{extension}"

limits={
    0:('bootloader/bootloader.bin',0x8000),
    0x8000:('partition_table/partition-table.bin',0x1000),
    0x10d000:('ota_data_initial.bin',0x2000),
    0x110000:('srmodels/srmodels.bin',0xf0000),
    0x200000:('amoled_216_factory.bin',0x800000),
    0xa00000:('storage.bin',0x600000),
}
def check(condition,message):
    if not condition:
        raise ValueError(message)

def check_image(data):
    # Standard IDF appended SHA-256. Stop before any mapped assets.
    check(data[0]==0xe9 and data[23]==1 and int.from_bytes(data[12:14],'little')==9,'Unexpected ESP image')
    pos=24
    checksum=0xef
    for _ in range(data[1]):
        size=struct.unpack_from('<I',data,pos+4)[0]
        pos+=8
        check(pos+size<=len(data),'Segment overflow')
        for b in memoryview(data)[pos:pos+size]:
            checksum^=b
        pos+=size
    end=(pos+16)&~15
    check(data[end-1]==checksum,'Invalid image checksum')
    check(hashlib.sha256(data[:end]).digest()==data[end:end+32],'Invalid image digest')
    return end+32

def assemble(build):
    entries={}
    for name in ['flash_args','flasher_args.json']:
        entries[name]=(build/name).read_bytes()
    args=json.loads(entries['flasher_args.json'])
    check(args['extra_esptool_args']['chip']=='esp32s3','Wrong target')
    check(args['flash_settings']==dict(flash_mode='dio',flash_freq='80m',flash_size='16MB'),'Wrong flash settings')
    files={int(addr,0):name for addr,name in args['flash_files'].items()}
    check(files=={a:b[0] for a,b in limits.items()},'Unexpected flash files')
    lines=entries['flash_args'].decode().splitlines()
    check({int(a,0):b for a,b in (line.split() for line in lines[1:])}==files,'Flash arguments disagree')
    partitions={}
    table=(build/files[0x8000]).read_bytes()
    for i in range(0,len(table),32):
        if table[i:i+2]!=b'\xaa\x50':
            break
        addr,size=struct.unpack_from('<II',table,i+4)
        partitions[addr]=size
    images=[]
    for addr,(name,limit) in limits.items():
        data=(build/name).read_bytes()
        if addr>=0x10000:
            check(partitions.get(addr)==limit,'Partition layout discrepancy')
        check(0<len(data)<=limit and addr+len(data)<=0x1000000,'Size overrun '+name)
        if addr in (0,0x200000):
            end=check_image(data)
            if addr:
                emotes=(build/'xiaozhi_emotes/emote_assets.bin').read_bytes()
                check(len(emotes)>0 and emotes in data[end:],'Missing expression pack')
        images.append(dict(offset=hex(addr),file=name,bytes=len(data),remaining=limit-len(data),
                           sha256=hashlib.sha256(data).hexdigest()))
        print(hex(addr),name,len(data),'free',limit-len(data))
        entries[name]=data
    descriptor = entries[files[0x200000]][48:80].split(b'\x00')[0]
    check(descriptor == VERSION.encode(), 'Application version mismatch')
    entries['partitions.csv']=(project/'partitions.csv').read_bytes()
    entries['manifest.json']=(json.dumps(dict(version=VERSION,board='ESP32-S3-Touch-AMOLED-2.16',idf='6.1.1',
                flash_bytes=16777216,images=images),indent=2)+'\n').encode()
    return entries


def archive(component, members, docs):
    path = release / filename(component)
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as z:
        for name, data in members.items():
            z.writestr(name, data)
        for name in docs:
            z.write(root/name, name)
    with zipfile.ZipFile(path) as z:
        check(z.testzip() is None and len(z.namelist()) == len(set(z.namelist())), "Bad archive")
        for name, data in members.items():
            check(z.read(name) == data, "Archive mismatch " + name)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=project/"build")
    parser.add_argument("--firmware-only", action="store_true", help="Skip Windows preview and companion apps")
    args = parser.parse_args()
    entries = assemble(args.build)
    release.mkdir(exist_ok=True)
    installer = (root/"tools/flash_cube.py").read_text("utf-8")
    digest = hashlib.sha256(entries["manifest.json"]).hexdigest()
    check(installer.count("MANIFEST = None") == 1, "Cannot pin manifest")
    bundle = {"images/"+k:v for k,v in entries.items()}
    bundle["tools/flash_cube.py"] = installer.replace("MANIFEST = None", f'MANIFEST = "{digest}"').encode()
    bundle["README.md"] = (root/"docs/FLASH.md").read_bytes()
    notices = ["LICENSE", "NOTICE", "THIRD_PARTY.md"]
    license_files = ["licenses/"+name for name in (root/"tools/license-files.txt").read_text("utf-8").splitlines()]
    packages = [archive("Firmware", bundle, notices + license_files +
                        ["Flash-CubeOS.cmd","requirements-flash.txt","examples/config.example.json"])]
    if args.firmware_only:
        print("Verified", packages[0])
        return
    preview = release / filename("Preview","exe")
    check(preview.is_file() and preview.read_bytes()[:2] == b"MZ", "Run tools/desktop.ps1 -Preview first")
    monitor = (root/"docs/MONITOR.md").read_bytes()
    cloud = (root/"docs/CLOUD.md").read_bytes()
    common = ["cube_cloud.py","linux_probe.py","cube_job.py"]
    packages.append(archive("Studio", {"README.md":monitor, "CLOUD.md":cloud}, notices +
        ["tools/"+n for n in common+["cube_link.py","cube_pc.py","studio.html"]] +
        ["CubeOS-Link.cmd","requirements.txt","examples/train_fc.py","examples/config.example.json"]))
    packages.append(archive("Linux", {"README.md":cloud, **{n:(root/"tools"/n).read_bytes()
                            for n in common+["cube_server.py"]}}, notices))
    packages.append(preview)
    (release/"SHA256SUMS.txt").write_bytes("".join(
        hashlib.sha256(path.read_bytes()).hexdigest()+"  "+path.name+"\n" for path in packages).encode())
    for path in packages:
        print("Verified",path.name,path.stat().st_size)


if __name__=="__main__":
    main()
