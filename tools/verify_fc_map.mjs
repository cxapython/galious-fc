// Optional project-external NES observation. No simulator is shipped or used by the importer.
// Usage: node tools/verify_fc_map.mjs /external/jsnes/src/index.js ROM PRIVATE_AUDIT.json
import fs from 'node:fs';
import {createHash} from 'node:crypto';
import {execFileSync} from 'node:child_process';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';

if (![5,6].includes(process.argv.length))
    throw Error('usage: verify_fc_map.mjs JSNES_3_ENTRY ROM PRIVATE_AUDIT.json [NATIVE_RENDERER]');
const [, , modulePath, romPath, auditPath, renderer] = process.argv;
const rom = fs.readFileSync(romPath);
const fingerprint = '4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a';
const audit = JSON.parse(fs.readFileSync(auditPath));
if (createHash('sha256').update(rom).digest('hex') !== fingerprint ||
    audit.sha256 !== fingerprint || audit.schema !== 'fc-j-f1-map-audit/2') throw Error('wrong ROM or audit schema');
if (renderer) {
    const digest = data => createHash('sha256').update(Buffer.from(data)).digest('hex');
    const expected = audit.regions.map(w => {
        const matrix = w.maps.flatMap(m => [...m.sectors.flat(), ...m.arena_row]);
        const layout = Object.keys(w.sectors).map(Number).sort((a,b) => a-b).flatMap(n => {
            const page = w.sectors[n];
            return [n, ...page.cells, ...page.collision.flat()];
        });
        return `${digest(matrix)} ${digest(layout)}`;
    }).join('\n');
    if (execFileSync(renderer, ['--audit', romPath], {encoding:'utf8'}).trim() !== expected)
        throw Error('native and Python static decoders disagree');
    console.log(JSON.stringify({nativeLayoutAudit:'all six regions match'}));
}
const {NES} = await import(pathToFileURL(resolve(modulePath)));
const n = new NES({emulateSound:false});
n.loadROM(rom);
const m = n.cpu.mem;
const snapshots = new Map();
for (let f = 0; f <= 360; ++f) {
    if (f === 20 || f === 37) n.buttonDown(1, 3);
    if (f === 21 || f === 38) n.buttonUp(1, 3);
    if (f === 180) n.buttonDown(1, 6);
    if (f === 320) n.buttonUp(1, 6);
    if (f === 345) n.buttonDown(1, 7);
    n.frame();
    if (renderer && [160,308,356].includes(f)) {
        const p = n.ppu;
        const camera = m[0x52]*256+m[0x51];
        // Palette writes from the previous phase are still latched at F160.
        const phase = f === 160 ? 0 : m[0x1a];
        const got = execFileSync(renderer, ['--indices', romPath, '0', '0', '4', String(camera), String(phase)]);
        const expect = new Uint8Array(256*192);
        const read = a => p.vramMem[p.vramMirrorTable[a]];
        for (let y = 0; y < 192; ++y) for (let x = 0; x < 256; ++x) {
            const ax = x+(camera&255), ay = y+32;
            const base = 0x2000+(((m[0x42]&1)+(ax>>8))&1)*0x400;
            const tx = (ax&255)>>3, ty = ay>>3;
            const attr = (read(base+0x3c0+(ty>>2)*8+(tx>>2)) >> ((ty&2)*2+(tx&2)))&3;
            const pattern = read(base+32*ty+tx)*16+(ay&7), bit = 7-(ax&7);
            const ink = ((read(pattern)>>bit)&1) | (((read(pattern+8)>>bit)&1)<<1);
            expect[y*256+x] = read(0x3f00+(ink ? attr*4+ink : 0));
        }
        match(got, expect, `native background against PPU F${f}`);
        console.log(JSON.stringify({nativeBackground:f, camera, phase, matchingPaletteIndices:expect.length}));
    }
    if ([159, 307, 308, 355, 356].includes(f)) snapshots.set(f, {
        frame:f, mode:m[0x18], world:m[0x27], page:m[0x58], row:m[0xa5],
        x:m[0xa2]*256+m[0xa1], y:m[0xa4]+48, cam:m[0x52]*256+m[0x51],
        chest:[m[0x30e],m[0x34e],m[0x36e],m[0x46e]],
    });
}
const start = snapshots.get(159);
if (start.world !== 0 || start.page !== 0x12 || start.row !== 4 || start.x !== 1408 || start.y !== 80 ||
    start.cam !== 1280 || String(start.chest) !== '2,16,80,58' || snapshots.get(308).page !== 0x11 ||
    snapshots.get(356).page !== 0x12 || [...snapshots.values()].some(f => f.mode !== start.mode || f.row !== start.row)) {
    throw Error(`opening/scroll observation changed: ${JSON.stringify([...snapshots.values()])}`);
}
console.log(JSON.stringify({naturalOpeningAndScroll:[...snapshots.values()]}));

// Isolated original decoder calls, not a playthrough. No NMI or frame timing.
const c = n.cpu;
c.write(0x2000, 0);
c.needNmi = c.prevNeedNmi = c.forcedNmi = c.runIrq = false;
c.irqFlags = 0;
c.F_INTERRUPT = 1;
function sample(pc) {
    c.push(0x6f); c.push(0xff); c.REG_PC = pc;
    for (let i = 0; i < 500000; ++i) {
        if (c.REG_PC === 0x7000) return;
        c.emulate();
    }
    throw Error(`routine ${pc.toString(16)} did not return`);
}
function match(actual, expected, where) {
    if (!Buffer.from(actual).equals(Buffer.from(expected))) throw Error(`mismatch: ${where}`);
}
const flags = [0x28,0xe8,0x08,0xf8,0xa8,0x20,0xe1,0xe2,0x23,0x24,0x28,0x28,0x28,0x0a,0x0a,0x0a];
for (const w of audit.regions) {
    m[0x27] = w.world; m[0x95] = 0;
    sample(0xc2d3); sample(0xd9dc); m[0x3a] = 0;
    let matrixSlots = 0, quads = 0;
    for (const variant of w.maps) {
        // Supply each candidate matrix pointer directly to the lookup. This
        // compares indexing, not which story state selects each candidate.
        m[0xce] = variant.address & 255; m[0xcf] = variant.address >> 8;
        for (const [row, ids] of [...variant.sectors, variant.arena_row].entries()) {
            for (const [col, id] of ids.entries()) {
                m[0xa2] = col; m[0xa5] = row;
                sample(0xdba3);
                if (m[0x58] !== id) throw Error(`matrix world ${w.world}, variant ${variant.selector}, ${col},${row}`);
                ++matrixSlots;
            }
        }
    }
    for (const [id, p] of Object.entries(w.sectors)) {
        m[0x4a] = Number(id); m[0x4b] = 255;
        sample(0xcab5);
        match(m.slice(0x1a0,0x1d0), p.cells, `world ${w.world} page ${id} layout`);
        const over = new Uint8Array(48);
        for (const [x,y,v] of p.replacements)
            over[(y>>1)*8+(x>>1)] |= v << (2*((x&1)^1)+4*((y&1)^1));
        match(m.slice(0x560,0x590), over, `world ${w.world} page ${id} overlay`);
        for (let i = 0; i < 48; ++i) {
            const x = i%8, y = i>>3;
            m[0x4c] = p.cells[i]; m[0x43] = (x<<3)|y; m[0x500+i] = over[i];
            sample(0xcb42); sample(0xcc98); sample(0xcb97);
            for (let q = 0; q < 4; ++q) {
                const packed = m[0x640+y*16+2*x+(q>>1)];
                const flag = flags[(packed >> (q&1 ? 0 : 4)) & 15];
                if (flag !== p.collision[y*2+(q>>1)][x*2+(q&1)])
                    throw Error(`world ${w.world} page ${id} metatile ${i} quadrant ${q}`);
                ++quads;
            }
        }
    }
    console.log(JSON.stringify({region:w.world, matrixSlots, pages:Object.keys(w.sectors).length, quads}));
}
