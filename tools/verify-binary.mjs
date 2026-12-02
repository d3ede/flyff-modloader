import fs from 'node:fs';
const file = process.argv[2];
const bytes = fs.readFileSync(file);
const pe = bytes.readUInt32LE(0x3c);
if(bytes.toString('ascii',pe,pe+4) !== 'PE\0\0' || bytes.readUInt16LE(pe+4) !== 0x14c || bytes.readUInt16LE(pe+24) !== 0x10b)
    throw Error('Expected x86 PE32 DLL');
const sections = pe+24+bytes.readUInt16LE(pe+20);
const offset = rva => {
    for(let i=0;i<bytes.readUInt16LE(pe+6);++i) {
        const s=sections+i*40, base=bytes.readUInt32LE(s+12), size=bytes.readUInt32LE(s+16);
        if(rva>=base && rva<base+size) return bytes.readUInt32LE(s+20)+rva-base;
    }
    throw Error('Unmapped RVA');
};
const directory=offset(bytes.readUInt32LE(pe+24+96));
if(bytes.readUInt32LE(directory+16)!==16 || bytes.readUInt32LE(directory+20)!==23 || bytes.readUInt32LE(directory+24)!==17)
    throw Error('Expected 23 exports with ordinals 16..38 (17 named)');
const functions=offset(bytes.readUInt32LE(directory+28));
for(let i=0;i<23;++i) if(!bytes.readUInt32LE(functions+4*i)) throw Error('Missing export');
const imports=offset(bytes.readUInt32LE(pe+24+104));
for(let i=imports;bytes.readUInt32LE(i+12);i+=20) {
    const at=offset(bytes.readUInt32LE(i+12)); const name=bytes.toString('ascii',at,bytes.indexOf(0,at));
    if(/libc\+\+|libstdc\+\+|libgcc|libwinpthread|d3d9\.dll/i.test(name)) throw Error('Unexpected dependency: '+name);
}
console.log('Verified x86 proxy, 23 exports and static C++ runtime: '+file);
