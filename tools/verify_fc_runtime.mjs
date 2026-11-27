// Isolated behavior of the pinned cartridge. No simulator in the app/importer.
// node tools/verify_fc_runtime.mjs /external/jsnes/src/index.js ROM
import { readFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';

const [, , modulePath, romPath] = process.argv;
if (!modulePath || !romPath) throw Error('usage: verify_fc_runtime.mjs /external/jsnes/src/index.js ROM');
const rom = readFileSync(romPath);
if (createHash('sha256').update(rom).digest('hex') !==
    '4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a') throw Error('not the pinned [f1] ROM');
const { NES } = await import(pathToFileURL(resolve(modulePath)));
const nes = new NES({ emulateSound:false });
nes.loadROM(rom);
for (let f=0; f<=160; ++f) {
    if (f===20 || f===37) nes.buttonDown(1,3);
    if (f===21 || f===38) nes.buttonUp(1,3);
    nes.frame();
}
const c=nes.cpu, m=c.mem;
c.write(0x2000,0);
c.needNmi=c.prevNeedNmi=c.forcedNmi=c.runIrq=false;
c.irqFlags=0; c.F_INTERRUPT=1;
function call(pc) {
    c.push(0x6f); c.push(0xff); c.REG_PC=pc;
    for (let i=0; i<500000; ++i) {
        if(c.REG_PC===0x7000) return;
        c.emulate();
    }
    throw Error(`routine ${pc.toString(16)} did not return`);
}
function equal(value,want,label) {
    if(JSON.stringify(value)!==JSON.stringify(want)) throw Error(`${label}: ${JSON.stringify(value)} != ${JSON.stringify(want)}`);
}
function items(id) {
    m.fill(0,0x7c6,0x7cd);
    if(id!==null)m[0x7c6+(id>>3)]|=0x80>>(id&7);
}
for(let slot=1;slot<=5;++slot) {
    const entries=[];
    for(const id of [null,slot+0x20,slot+0x21]) {
        items(id);m[0x27]=0;m[0x60]=slot;call(0xfb18);
        entries.push({item:id,kind:m[0x66]});
    }
    equal(entries.map(e=>e.kind),[0x15,0x15,0x14],`castle slot ${slot}`);
    console.log(JSON.stringify({probe:'castle service $FB18',slot,entries}));
}
items(null);
m[0x78]=0x22;m[0x7c3]=m[0x7c4]=8;m[0xb2]=4;m[0xb3]=0;m[0x7c0]=0;m[0x7c1]=1;
call(0xe506);
const vitality=[m[0x7c3],m[0x7c4],m[0xb2],m[0xb3]];
equal(vitality,[16,16,16,0],'first Great Key vitality');
console.log(JSON.stringify({probe:'Great Key $E506',vitality}));
for(const key of [false,true]) {
    items(key?0x27:null);
    m[0x27]=5;m[0x95]=0;call(0xc2d3);
    m[0xa2]=1;m[0xa1]=48;m[0xa5]=m[0x54]=m[0x56];m[0xa4]=32;call(0xdba3);
    const page=m[0x58];
    m[0x18]=8;m[0x5ed]=48;m[0x5ee]=1;m[0x5f0]=32;m[0x5f1]=m[0x56];call(0xfc22);
    const result=[page,m[0x18],m[0xa2]*256+m[0xa1],m[0xa4]+48,m[0xa5],m[0x52]*256+m[0x51]];
    equal(result,key?[0x27,5,1152,80,6,1024]:[0x25,5,304,80,6,176],'W5 final gate');
    console.log(JSON.stringify({probe:'W5 gate $FC22',key,result}));
}
// The final gate has initialized the variant and rescue coordinates; rebuild
// the scrolling collision buffer before applying the isolated weapon routine.
const x=128,y=90;
m[0x3a]=0;call(0xd9dc);call(0xc978);
for(let i=0;i<32&&m[0x44]!==255;++i) call(0xc98c);
equal(m[0x44],255,'finished scrolling buffer rebuild');
const probe=()=>{c.REG_ACC=x;c.REG_Y=y;call(0xcd19);return c.REG_ACC;};
const collision=[probe()];
for(let i=0;i<4;++i) {c.REG_X=x;c.REG_Y=y;call(0xf53b);collision.push(probe());}
equal(collision,[0xf8,0xf8,0xf8,0xe8,0xe8],'W5 intact/cracked/exposed collision');
console.log(JSON.stringify({probe:'W5 $2C cover $F53B',worldX:1024+x,y,collision}));
// $E6EB switches the horizontal page and camera. Unlike the preparation call
// at $E67E, it does not zero the character's low X or change its Y.
for(let world=1;world<=5;++world) {
    m[0x27]=world;m[0x95]=1;call(0xc2d3);
    const y=world===3?32:160;
    m[0xa1]=0x85;m[0xa2]=1;m[0xa4]=y;m[0xa5]=m[0x56];m[0x51]=0;m[0x52]=1;
    m[0x126]=m[0x128]=0;
    call(0xe6eb);
    const anchor=[m[0xa2]*256+m[0xa1],m[0xa4]+48,m[0x52]*256+m[0x51]];
    equal(anchor,[0x285,y+48,512],`W${world} arena switch leaves local X/Y intact`);
    console.log(JSON.stringify({probe:'boss anchor $E6EB',world,anchor}));
}
