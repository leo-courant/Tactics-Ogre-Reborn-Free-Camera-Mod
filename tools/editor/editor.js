// Hidden Sides editor (ticket 19): view a map with its Hidden Sides, and paint
// the game's own tiles onto the new faces. The server (serve.py) hands over the
// map's vertex block and colour atlas, and runs the generator with the edits on
// top (the same C as the mod), so what shows here is what the mod builds.
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';

const STEP = 1 / Math.sqrt(6); // one height step, in world units
const STRIDE = 9; // floats per 36-byte vertex: pos 3, nrm 3, colour (BGRA bytes) 1, uv 2
const AW = 2048, AH = 1024; // the atlas, on every map
// The Default View's forward vector (docs/camera-code.md, tools/hstest/render.c).
const F0 = new THREE.Vector3(-0.612, -0.5, -0.612).normalize();

const $ = (id) => document.getElementById(id);
const ui = {
  map: $('map'), mode: $('mode'), hs: $('hs'), tint: $('tint'), cull: $('cull'), nearest: $('nearest'), persp: $('persp'),
  painted: $('painted'), stats: $('stats'), pick: $('pick'), mapname: $('mapname'), status: $('status'),
  swatch: $('swatch'), brush: $('brush'), side: $('side'), atlasCanvas: $('atlasCanvas'), save: $('save'),
  tiles: $('tiles'), mapsPane: $('mapsPane'), mapGrid: $('mapGrid'), mapFilter: $('mapFilter'), mapShow: $('mapShow'), mapAll: $('mapAll'),
  done: $('done'), holes: $('holes'), holesNote: $('holesNote'), shared: $('shared'), blockBtn: $('block'),
  clipRow: $('clipRow'), clipCanvas: $('clipCanvas'), clipLabel: $('clipLabel'),
};

const renderer = new THREE.WebGLRenderer({ antialias: true, preserveDrawingBuffer: true });
renderer.setPixelRatio(window.devicePixelRatio);
renderer.outputColorSpace = THREE.LinearSRGBColorSpace; // the shader writes the game's own values
$('view').appendChild(renderer.domElement);
const scene = new THREE.Scene();
scene.background = new THREE.Color().setRGB(40 / 255, 70 / 255, 110 / 255, THREE.LinearSRGBColorSpace);
// The game's camera is orthographic (docs/camera-code.md); perspective is a toggle.
const ortho = new THREE.OrthographicCamera(-1, 1, 1, -1, 0.1, 2000);
const persp = new THREE.PerspectiveCamera(20, 1, 0.1, 2000);
let camera = ortho;
const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = false;
controls.addEventListener('change', render);

// texel x vertex colour / 128, as tools/hstest/render.c guesses the game's bg shader does
const material = new THREE.ShaderMaterial({
  uniforms: { atlas: { value: null }, tint: { value: 0 } },
  vertexShader: `
    attribute vec4 bgra;
    varying vec2 vUv;
    varying vec3 vCol;
    void main() {
      vUv = uv;
      vCol = bgra.zyx;
      gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
    }`,
  fragmentShader: `
    uniform sampler2D atlas;
    uniform float tint;
    varying vec2 vUv;
    varying vec3 vCol;
    void main() {
      vec4 t = texture2D(atlas, vUv);
      if (t.a < 0.5) discard; // the game cuts these texels out: the sky shows through (ticket 46)
      vec3 c = min(t.rgb * vCol * (255.0 / 128.0), 1.0);
      gl_FragColor = vec4(mix(c, vec3(0.9, 0.15, 0.8), tint), 1.0);
    }`,
});
const newMaterial = material.clone();
// the paste preview: drawn just in front of the new faces it would paint
const ghostMaterial = material.clone();
Object.assign(ghostMaterial, { side: THREE.DoubleSide, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 });

let mapMesh = null, newMesh = null, info = null, side = THREE.FrontSide, maps = [];
// Ticket 34, a floating map's base: the mod draws two views. A turned view (any Yaw Offset) draws the
// map without the triangles hide names (mapTurned) and every new face (newMesh); the Default View draws
// the map whole and the new faces without the turned-only ones (newMesh0). The copies keep every
// triangle in place, the left-out ones made degenerate, so faceIndex still names the map's triangle
// and shows[] stays per new triangle. Both are null on a map that doesn't float.
let mapTurned = null, newMesh0 = null, hideKey = '';
let meshF32 = null; // the map's vertices, for the eyedropper and the swatch
let atlasData = null, atlasImage = null; // the atlas's pixels, for the swatch and the atlas picker
let shows = []; // per new triangle: its tile and what it shows (an edit), from the generator
const outline = new THREE.LineLoop(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ color: 0xffff00, depthTest: false }));
outline.renderOrder = 2;
outline.visible = false;
const paintedLines = new THREE.LineSegments(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ color: 0x40e0ff }));
paintedLines.renderOrder = 1;
scene.add(outline, paintedLines);

// A copy of a triangle list with the triangles drop(t) names collapsed to a point.
function without(buf, drop) {
  const f = new Float32Array(buf.slice(0));
  for (let t = 0; t < f.length / (3 * STRIDE); t++) {
    if (!drop(t)) continue;
    const o = t * 3 * STRIDE;
    for (let j = 1; j < 3; j++) f.copyWithin(o + j * STRIDE, o, o + 3);
  }
  return f.buffer;
}

function geometry(buf) {
  const g = new THREE.BufferGeometry();
  const f = new THREE.InterleavedBuffer(new Float32Array(buf), STRIDE);
  g.setAttribute('position', new THREE.InterleavedBufferAttribute(f, 3, 0));
  g.setAttribute('normal', new THREE.InterleavedBufferAttribute(f, 3, 3));
  g.setAttribute('uv', new THREE.InterleavedBufferAttribute(f, 2, 7));
  g.setAttribute('bgra', new THREE.InterleavedBufferAttribute(new THREE.InterleavedBuffer(new Uint8Array(buf), 36), 4, 24, true));
  g.computeBoundingSphere();
  g.computeBoundingBox();
  return g;
}

// The game's front-face winding, from the map's own faces (as render.c finds it).
function winding(buf) {
  const v = new Float32Array(buf);
  const a = new THREE.Vector3(), b = new THREE.Vector3(), c = new THREE.Vector3(), n = new THREE.Vector3();
  let w = 0;
  for (let t = 0; t < v.length / (3 * STRIDE); t++) {
    const o = t * 3 * STRIDE;
    a.fromArray(v, o), b.fromArray(v, o + STRIDE), c.fromArray(v, o + 2 * STRIDE), n.fromArray(v, o + 3);
    w += b.sub(a).cross(c.sub(a)).dot(n) > 0 ? 1 : -1;
  }
  return w >= 0 ? THREE.FrontSide : THREE.BackSide;
}

async function fetchOk(url, how, opts) {
  const r = await fetch(url, opts);
  if (!r.ok) throw new Error(`${url}: ${r.status} ${await r.text()}`);
  return r[how]();
}

// ---- edits: the text format of mod/edits/*.txt (tools/editor/README.md), as hidden_sides.c reads it ----

const num = (v) => {
  const t = (+v).toFixed(4).replace(/0+$/, '').replace(/\.$/, '');
  return t === '-0' ? '0' : t;
};
const faceName = (axis, sign) => (sign > 0 ? '+' : '-') + (axis === 0 ? 'x' : 'z');
function readFace(t) {
  const m = /^([+-])([xz])$/.exec(t);
  return m && { axis: m[2] === 'x' ? 0 : 2, sign: m[1] === '+' ? 1 : -1 };
}
const isNum = (t) => /^[+-]?(\d+\.?\d*|\.\d+)$/.test(t);
const isInt = (t) => /^[+-]?\d+$/.test(t);

// A tile's facing: -1 (the -x and -z walls), or +1 for a floating map's front faces (ticket 48).
const signOf = (e) => (e.sign > 0 ? 1 : -1);
function formatEdit(e) {
  let t = `${faceName(e.axis, signOf(e))} ${num(e.plane)} ${e.s} ${e.k} `;
  if (e.kind === 'side') t += `side ${faceName(e.src_axis, e.src_sign)} ${num(e.src_plane)} ${e.src_s} ${e.src_k}`;
  else if (e.kind === 'top') t += `top ${e.src_s} ${e.src_k}`;
  else t += `rect ${e.rect.map(num).join(' ')}`;
  if (e.mirror) t += ' m';
  if (e.turns & 3) t += ` r${e.turns & 3}`;
  return t;
}

// One line of the format, or null if it isn't one.
function parseEdit(line) {
  const tok = line.split('#')[0].trim().split(/\s+/);
  const f = readFace(tok[0]);
  if (!f || tok.length < 5 || !isNum(tok[1]) || !isInt(tok[2]) || !isInt(tok[3])) return null;
  const e = { axis: f.axis, sign: f.sign, plane: +tok[1], s: +tok[2], k: +tok[3], kind: tok[4], mirror: 0, turns: 0 };
  let i;
  if (e.kind === 'side') {
    const g = readFace(tok[5]);
    if (!g || !isNum(tok[6]) || !isInt(tok[7]) || !isInt(tok[8])) return null;
    Object.assign(e, { src_axis: g.axis, src_sign: g.sign, src_plane: +tok[6], src_s: +tok[7], src_k: +tok[8] });
    i = 9;
  } else if (e.kind === 'top') {
    if (!isInt(tok[5]) || !isInt(tok[6])) return null;
    Object.assign(e, { src_s: +tok[5], src_k: +tok[6] });
    i = 7;
  } else if (e.kind === 'rect') {
    if (!tok.slice(5, 9).every(isNum) || tok.length < 9) return null;
    e.rect = tok.slice(5, 9).map(Number);
    i = 9;
  } else return null;
  for (; i < tok.length; i++) {
    if (tok[i] === 'm') e.mirror = 1;
    else if (/^r[123]$/.test(tok[i])) e.turns = +tok[i][1];
    else return null;
  }
  return e;
}

const tileKey = (e) => `${signOf(e)} ${e.axis} ${num(e.plane)} ${e.s} ${e.k}`;
let edits = new Map(); // tile key -> edit

// Ticket 48: cuts of a floating map's base, a line `base X Z K` each: the block under the cell at
// corner (X, Z) ends at step K. Kept apart from the tiles; saved after them.
// Ticket 60: on the twelve sky maps a `foot X Z K` line instead, which also deepens: the block ends at
// step K, above or below the generator's underside. Each cell keeps the kind of line it was read with
// until it is edited, so a saved file's lines come back as they were.
let cuts = new Map(); // "X Z" -> {k, kind: 'base' | 'foot'}
let base = new Map(); // "X Z" -> {x, z, top, bot, low, own, cut, deep} (steps), from the generator: the cells of the base
const formatCut = (key, c) => `${c.kind} ${key} ${c.k}`;
function parseCut(line) {
  const m = /^(base|foot) (-?\d+) (-?\d+) (-?\d+)$/.exec(line.split('#')[0].trim().replace(/\s+/g, ' '));
  return m && { key: `${+m[2]} ${+m[3]}`, k: +m[4], kind: m[1] };
}
// Ticket 60: the generator takes foot lines on the twelve sky maps only (its base table gives them a depth limit).
const footMap = () => [...base.values()].some((c) => c.deep !== null && c.deep !== undefined);
let editsBroken = ''; // a saved file this page can't read or mustn't write: painting stays off, so it isn't overwritten
let done = false; // the user's mark that this mesh is finished (a "done" line)
let holes = null; // the user's mark that this mesh has holes or missing pieces: null, or their note ('' for none)
let editsFile = null; // the server's word on this map's edits file: its name, the meshes it serves and their map files

// One mesh line per mesh of the map: the same map can come as several (ticket 24, same-maps.txt).
function editsText() {
  const list = [...edits.values()].sort((a, b) => signOf(a) - signOf(b) || a.axis - b.axis || a.plane - b.plane || a.s - b.s || a.k - b.k);
  const cutLines = [...cuts].map(([key, c]) => formatCut(key, c)).sort();
  const several = editsFile.meshes.length > 1;
  return `# Hidden Sides edits (ticket 19), painted in tools/editor, for the map files with ${several ? 'these meshes' : 'this mesh'}:\n` +
    editsFile.meshes.map((m) => `#   ${m.variants.join(' ')}\n`).join('') +
    (several ? `# They are one map (tools/editor/same-maps.txt); a tile a mesh doesn't have is skipped there.\n` : '') +
    `# Coordinates only: which of the game's own textures each new tile shows.\n` +
    editsFile.meshes.map((m) => `mesh ${m.vertices} ${m.sum}\n`).join('') + (done ? 'done\n' : '') + (holes === null ? '' : `holes${holes ? ' ' + holes : ''}\n`) + list.map(formatEdit).join('\n') + (list.length ? '\n' : '') +
    cutLines.map((l) => l + '\n').join('');
}

function readEdits(text) {
  const out = new Map(), cutsRead = new Map();
  let mesh = null, bad = 0, isDone = false, holesNote = null;
  text.split('\n').forEach((line, i) => {
    const t = line.split('#')[0].trim();
    if (!t) return;
    if (t.startsWith('mesh ')) { mesh = t.split(/\s+/); return; }
    if (t === 'done') { isDone = true; return; }
    if (t === 'holes' || t.startsWith('holes ')) { holesNote = t.slice(6).trim(); return; }
    const c = parseCut(t);
    if (c) { cutsRead.set(c.key, { k: c.k, kind: c.kind }); return; } // a later line for a cell wins, as in hs_parse_edits
    const e = parseEdit(t);
    if (!e) bad = bad || i + 1;
    else out.set(tileKey(e), e);
  });
  return { edits: out, cuts: cutsRead, mesh, bad, done: isDone, holes: holesNote };
}

// The other map files that share this one's edits, as short names (_t20, or the whole name):
// first those with its mesh, then those of the same map with another mesh.
function sharedWith(name, file = editsFile) {
  const base = name.replace(/_t\d+$/, '');
  const short = (v) => (v.startsWith(base + '_t') ? v.slice(base.length + 1) : v);
  const mine = file.meshes.find((m) => m.variants.includes(name));
  return {
    mesh: mine.variants.filter((v) => v !== name).map(short),
    map: file.meshes.filter((m) => m !== mine).flatMap((m) => m.variants).map(short),
  };
}
function sharedNote(o) {
  const all = [...o.mesh, ...o.map];
  return all.length ? ` (shared with ${all.join(', ')})` : '';
}

// ---- the brush: which of the game's textures to paint, as the user saw it ----
// A brush maps the tile as seen on screen (u to the right, v up) to its source:
// mirrored first if ms, then turned. The same convention as hs_edit (mirror,
// then (u, v) becomes (v, 1 - u) per turn), but on screen: a side face's s axis
// runs to the screen's right on -x and +z faces, to its left on +x and -z faces.
const rightSign = (axis, sign) => (axis === 0 ? -sign : sign);
let brush = null; // {kind, src_*, rect, ms, turns, label}
let tool = 'view';
let deepTool = false; // the Deepen button: the base tool with every click a Ctrl+click (sky maps only)

function brushFromEdit(e) { // what a painted or generated new tile shows
  const b = { kind: e.kind, ms: (e.mirror ? 1 : 0) ^ (rightSign(e.axis, signOf(e)) < 0 ? 1 : 0), turns: e.turns & 3 };
  for (const k of ['src_axis', 'src_sign', 'src_plane', 'src_s', 'src_k']) b[k] = e[k];
  if (e.rect) b.rect = [...e.rect];
  return b;
}

// The edit that paints a brush onto a new tile: the current brush (with Full block), or a pasted tile's.
function stamp(tile, b = brush, block = blockOn()) {
  const e = { axis: tile.axis, sign: signOf(tile), plane: tile.plane, s: tile.s, k: tile.k, kind: b.kind,
    mirror: b.ms ^ (rightSign(tile.axis, signOf(tile)) < 0 ? 1 : 0), turns: b.turns & 3 };
  for (const k of ['src_axis', 'src_sign', 'src_plane', 'src_s', 'src_k']) if (b[k] !== undefined) e[k] = b[k];
  if (b.rect) e.rect = [...b.rect];
  if (block) e.src_k = b.blockLo + (halfAt(tile) === 'top' ? 1 : 0);
  return e;
}

// ---- full block: the game draws one block of a wall (a cell wide, two steps tall) as two tiles,
// a top half and a bottom half, counted down from the top of the wall. With Full block on, the brush
// is the picked tile and its other half, and each tile painted gets the half its place on the wall
// asks for. Each painted tile is still one ordinary side edit. ----
let fullBlock = false;
let newTiles = new Set(); // the tile keys of the new faces, from the generator
let showsAt = new Map(); // tile key -> what that new tile shows (an edit), from the generator
const blockOn = () => fullBlock && brush && brush.blockLo != null;
// The step of the top of the run of tiles that holds step k (has(k): whether a tile is at k).
function runTop(has, k) {
  while (has(k + 1)) k++;
  return k;
}
const isTopHalf = (top, k) => (top - k) % 2 === 0;
// Which half of the brush's block a new tile shows: by its place in its column of new tiles
// (top half at the top, then alternating); turned 180°, the halves swap.
function halfAt(tile) {
  const top = runTop((k) => newTiles.has(tileKey({ ...tile, k })), tile.k);
  return isTopHalf(top, tile.k) !== ((brush.turns & 3) === 2) ? 'top' : 'bottom';
}
// A side source's texture at a point of its own (u, v).
function tileUV(tris, q) {
  for (const t of tris) {
    const w = bary(t.l[0], t.l[1], t.l[2], q);
    if (w && w.every((x) => x >= -1e-3)) return [0, 1].map((i) => w[0] * t.uv[0][i] + w[1] * t.uv[1][i] + w[2] * t.uv[2][i]);
  }
  return null;
}
// Whether the upper tile goes on where the lower one stops, in the atlas: one patch cut in two.
function continues(lower, upper) {
  return [0, 1].every((u) => {
    const a = tileUV(lower, [u, 1]), b = tileUV(upper, [u, 0]);
    return a && b && Math.abs(a[0] - b[0]) * AW < 0.6 && Math.abs(a[1] - b[1]) * AH < 0.6;
  });
}
// The step of the bottom half of the block a side source belongs to, or null if it has no other half.
// The other half is the whole tile above or below that goes on in the atlas; when that doesn't tell,
// the one the wall's top says (blocks counted down from the top of the map's own wall).
function blockOf(b) {
  if (!b || b.kind !== 'side') return null;
  const at = (k) => { const t = sourceTris({ ...b, src_k: k }); return t.length && isWhole(t) ? t : null; };
  const here = at(b.src_k);
  if (!here) return null;
  const up = at(b.src_k + 1), down = at(b.src_k - 1);
  const goesUp = !!up && continues(here, up), goesDown = !!down && continues(down, here);
  if (goesUp !== goesDown) return goesUp ? b.src_k : b.src_k - 1;
  // a top half pairs with the tile below it, a bottom half with the one above; else whichever there is
  const first = isTopHalf(runTop((k) => !!at(k), b.src_k), b.src_k) ? [down, up] : [up, down];
  const other = first[0] || first[1];
  return !other ? null : other === up ? b.src_k : b.src_k - 1;
}

function brushLabel(b) {
  if (!b) return 'none: pick one (I, or Alt+click), or from the atlas (A)';
  const src = b.kind === 'side' ? `side ${faceName(b.src_axis, b.src_sign)} ${num(b.src_plane)}, cell ${b.src_s}, ` +
      (fullBlock && b.blockLo != null ? `full block, steps ${b.blockLo} and ${b.blockLo + 1}` : `step ${b.src_k}`)
    : b.kind === 'top' ? `top of cell ${b.src_s},${b.src_k}`
      : `atlas ${Math.round(b.rect[0] * AW)},${Math.round(b.rect[1] * AH)} to ${Math.round(b.rect[2] * AW)},${Math.round(b.rect[3] * AH)}`;
  return src + (b.ms ? ', mirrored' : '') + (b.turns ? `, turned ${b.turns * 90}°` : '');
}

// Why Full block can't pair the current brush, or '' if it does (or is off).
function blockNote() {
  if (!fullBlock || !brush || brush.blockLo != null) return '';
  return brush.kind === 'side' ? 'Full block: this tile has no other half above or below it, so it paints on its own.'
    : 'Full block pairs side tiles only; this texture paints on its own.';
}

// A mesh point in a source tile's own (u, v), as src_local in hidden_sides.c.
function srcLocal(src, v, o) {
  if (src.kind === 'top') return [v[o] - src.src_s, v[o + 2] - src.src_k];
  const sa = src.src_axis === 0 ? 2 : 0;
  return [v[o + sa] - src.src_s, v[o + 1] / STEP - src.src_k];
}

// The mesh triangles that paint a source tile (edit_sources in hidden_sides.c).
function sourceTris(src) {
  const v = meshF32, out = [];
  for (let t = 0; t < v.length / (3 * STRIDE); t++) {
    const o = t * 3 * STRIDE, n = [v[o + 3], v[o + 4], v[o + 5]];
    if (src.kind === 'top' ? n[1] <= 0.3
      : n[src.src_axis] * src.src_sign < 0.95 || Math.abs(v[o + src.src_axis] - src.src_plane) > 2e-3) continue;
    const l = [0, 1, 2].map((i) => srcLocal(src, v, o + i * STRIDE));
    const lo = [Math.min(...l.map((p) => p[0])), Math.min(...l.map((p) => p[1]))];
    const hi = [Math.max(...l.map((p) => p[0])), Math.max(...l.map((p) => p[1]))];
    if (hi[0] <= 1e-4 || lo[0] >= 1 - 1e-4 || hi[1] <= 1e-4 || lo[1] >= 1 - 1e-4) continue;
    out.push({ l, uv: [0, 1, 2].map((i) => [v[o + i * STRIDE + 7], v[o + i * STRIDE + 8]]),
      cy: (v[o + 1] + v[o + STRIDE + 1] + v[o + 2 * STRIDE + 1]) / 3 });
  }
  if (src.kind !== 'top') return out;
  const top = Math.max(...out.map((t) => t.cy));
  return out.filter((t) => t.cy > top - 1.5 * STEP);
}

function bary(a, b, c, q) {
  const d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1]);
  if (Math.abs(d) < 1e-12) return null;
  const w0 = ((b[1] - c[1]) * (q[0] - c[0]) + (c[0] - b[0]) * (q[1] - c[1])) / d;
  const w1 = ((c[1] - a[1]) * (q[0] - c[0]) + (a[0] - c[0]) * (q[1] - c[1])) / d;
  return [w0, w1, 1 - w0 - w1];
}

// Screen (u, v) of the tile to the source's own (u, v): mirror, then turns.
function brushMap(b, u, v) {
  if (b.ms) u = 1 - u;
  for (let i = 0; i < (b.turns & 3); i++) [u, v] = [v, 1 - u];
  return [u, v];
}

// The brush drawn into the swatch, as it will look on a face: with Full block, both halves stacked.
function drawSwatch() {
  ui.brush.textContent = brushLabel(brush);
  ui.blockBtn.classList.toggle('on', fullBlock);
  if (!blockOn()) { drawSource(ui.swatch, brush); return; }
  const g = ui.swatch.getContext('2d'), N = ui.swatch.width, half = document.createElement('canvas');
  half.width = half.height = N;
  g.clearRect(0, 0, N, N);
  g.imageSmoothingEnabled = false;
  const flip = (brush.turns & 3) === 2 ? 1 : 0;
  [1 - flip, flip].forEach((up, row) => { // row 0 is the top of the swatch
    drawSource(half, { ...brush, src_k: brush.blockLo + up });
    g.drawImage(half, 0, row * N / 2, N, N / 2);
  });
}

// A texture source drawn into a canvas, as it looks on a face (tris: its triangles, if known).
function drawSource(cv, brush, tris) {
  const g = cv.getContext('2d'), N = cv.width;
  g.clearRect(0, 0, N, N);
  if (!brush || !atlasData) return;
  tris = tris || (brush.kind === 'rect' ? null : sourceTris(brush));
  const img = g.createImageData(N, N);
  for (let py = 0; py < N; py++) {
    for (let px = 0; px < N; px++) {
      const [u, v] = brushMap(brush, (px + 0.5) / N, 1 - (py + 0.5) / N);
      let uv = null;
      if (brush.kind === 'rect') uv = [brush.rect[0] + u * (brush.rect[2] - brush.rect[0]), brush.rect[3] - v * (brush.rect[3] - brush.rect[1])];
      else {
        for (const t of tris) {
          const w = bary(t.l[0], t.l[1], t.l[2], [u, v]);
          if (w && w.every((x) => x >= -1e-4)) { uv = [0, 1].map((k) => w[0] * t.uv[0][k] + w[1] * t.uv[1][k] + w[2] * t.uv[2][k]); break; }
        }
      }
      const o = 4 * (py * N + px);
      if (!uv) { img.data[o + 3] = 0; continue; }
      const ax = Math.floor((uv[0] - Math.floor(uv[0])) * AW) % AW, ay = Math.floor((uv[1] - Math.floor(uv[1])) * AH) % AH; // repeats, as the game's
      const a = 4 * (ay * AW + ax);
      img.data[o] = atlasData[a], img.data[o + 1] = atlasData[a + 1], img.data[o + 2] = atlasData[a + 2], img.data[o + 3] = 255;
    }
  }
  g.putImageData(img, 0, 0);
}

function setBrush(b) {
  brush = b;
  if (b) b.blockLo = fullBlock ? blockOf(b) : null;
  drawSwatch();
  drawAtlas();
  for (const el of ui.tiles.querySelectorAll('canvas')) el.classList.toggle('on', !!b && el.dataset.key === sourceKey(b));
}

// ---- loading, previewing, saving ----

let loadSeq = 0, dirty = false;
const status = (t) => { ui.status.textContent = t; };
// The cuts of the base for the status line (ticket 48): " and 3 cut blocks" or ''.
const cutsNote = () => (cuts.size ? ` and ${cuts.size} cut block${cuts.size > 1 ? 's' : ''} of the base` : '');
// The marks for the status line: ", marked done and with holes," or ''.
function marksNote() {
  const m = [done && 'done', holes !== null && 'with holes'].filter(Boolean);
  return m.length ? `, marked ${m.join(' and ')},` : '';
}

// The holes checkbox and its note box show the mark as it is now.
function showHoles() {
  ui.holes.checked = holes !== null;
  ui.holesNote.hidden = holes === null;
  if (document.activeElement !== ui.holesNote) ui.holesNote.value = holes || '';
}

function setDirty(d) {
  dirty = d;
  ui.save.textContent = d ? 'Save ● (Ctrl+S)' : 'Saved';
  ui.save.classList.toggle('on', d);
  drawMaps();
}
const canPaint = () => ui.mode.value === 'on' && !editsBroken && info;
const canSave = () => !editsBroken && info;

// Opens a map, asking first if this one has unsaved painted tiles.
function goMap(name) {
  if (info && name === info.name) { showMaps(false); return; }
  if (dirty && !confirm(`${info.name} has unsaved changes. Leave without saving?`)) {
    ui.map.value = info.name;
    return;
  }
  ui.map.value = name;
  showMaps(false);
  load(name);
}

async function load(name, keepView) {
  const seq = ++loadSeq;
  ui.stats.textContent = `loading ${name} ...`;
  ui.pick.textContent = '';
  undoStack.length = redoStack.length = 0;
  try {
    const [inf, mesh, tex, saved] = await Promise.all([
      fetchOk(`/api/map/${name}/info`, 'json'),
      fetchOk(`/api/map/${name}/mesh.bin`, 'arrayBuffer'),
      new THREE.TextureLoader().loadAsync(`/api/map/${name}/atlas.png`),
      fetchOk(`/api/map/${name}/edits`, 'json'),
    ]);
    if (seq !== loadSeq) return;
    info = inf;
    tex.flipY = false; // uv (0,0) is the atlas's first row
    tex.colorSpace = THREE.NoColorSpace;
    tex.generateMipmaps = false;
    // Ticket 75: the game repeats the atlas past 1, as bg111_01's own sides need (u up to 1.9); clamped,
    // those tiles read the atlas's see-through edge and vanished (and every new face copied from them)
    tex.wrapS = tex.wrapT = THREE.RepeatWrapping;
    setFilter(tex);
    for (const m of [mapMesh, mapTurned]) if (m) { scene.remove(m); m.geometry.dispose(); }
    mapTurned = null, hideKey = '';
    material.uniforms.atlas.value?.dispose();
    material.uniforms.atlas.value = newMaterial.uniforms.atlas.value = ghostMaterial.uniforms.atlas.value = tex;
    atlasImage = tex.image;
    const cv = document.createElement('canvas');
    cv.width = AW, cv.height = AH;
    const g = cv.getContext('2d', { willReadFrequently: true });
    g.drawImage(atlasImage, 0, 0);
    atlasData = g.getImageData(0, 0, AW, AH).data;
    side = winding(mesh);
    meshF32 = new Float32Array(mesh);
    mapMesh = new THREE.Mesh(geometry(mesh), material);
    scene.add(mapMesh);

    keepClip(editsFile && editsFile.key === saved.key);
    editsFile = saved;
    const r = readEdits(saved.text);
    edits = r.edits;
    cuts = r.cuts;
    done = r.done;
    ui.done.checked = done;
    holes = r.holes;
    showHoles();
    setDirty(false);
    const where = `mod/edits/${saved.file}`;
    editsBroken = saved.refuse || (r.bad ? `${where} line ${r.bad} isn't an edit: painting is off until it's fixed` : '');
    ui.done.disabled = ui.holes.disabled = ui.holesNote.disabled = !!editsBroken;
    const others = sharedWith(name, saved);
    const merged = saved.others.length ? `, merged with ${saved.others.map((f) => 'mod/edits/' + f).join(', ')}, ` +
      `painted before these maps were joined. Saving writes the map to ${where}; the other ${saved.others.length > 1 ? 'files stay' : 'file stays'} as ${saved.others.length > 1 ? 'they are' : 'it is'}, ` +
      `so a tile erased here that ${saved.others.length > 1 ? 'they paint' : 'it paints'} comes back` : '';
    status(editsBroken || (saved.exists ? `${edits.size} painted tiles${cutsNote()}${marksNote()} loaded from ${where}${merged}${sharedNote(others)}`
      : 'No painted tiles yet.'));
    ui.mapname.textContent = `${info.mapname}  ${info.width}×${info.depth}`;
    ui.shared.textContent = [
      others.mesh.length ? `Same mesh as ${others.mesh.join(', ')}.` : '',
      others.map.length ? `Same map as ${others.map.join(', ')}, with ${saved.meshes.length - 1 > 1 ? 'other meshes' : 'another mesh'}: ` +
        'tiles painted on either show on both, and a tile one of them doesn\'t have is skipped there.' : '',
      others.mesh.length || others.map.length ? 'Painted tiles and the done and holes marks are shared.' : '',
    ].filter(Boolean).join(' ');
    if (location.hash.slice(1) !== name) history.replaceState(null, '', '#' + name);
    await preview(true);
    if (seq !== loadSeq) return;
    if (!keepView) gameView(0);
    buildTiles();
    drawSwatch();
    drawAtlas();
    render();
  } catch (e) {
    ui.stats.textContent = String(e);
  }
}

// Runs the generator with the current edits; one request at a time, the latest wins.
let inflight = false, again = false;
async function preview(force) {
  if (inflight && !force) { again = true; return; }
  inflight = true;
  const seq = loadSeq, name = info.name;
  try {
    do {
      again = false;
      const mode = ui.mode.value;
      const r = await fetchOk(`/api/map/${name}/preview?mode=${mode}`, 'json',
        { method: 'POST', body: mode === 'on' ? editsText() : '' });
      if (seq !== loadSeq) return;
      const bin = Uint8Array.from(atob(r.new), (ch) => ch.charCodeAt(0)).buffer;
      for (const m of [newMesh, newMesh0]) if (m) { scene.remove(m); m.geometry.dispose(); }
      newMesh = new THREE.Mesh(geometry(bin), newMaterial);
      newMesh.userData.isNew = true;
      scene.add(newMesh);
      const turned = Uint8Array.from(atob(r.turned || ''), (ch) => ch.charCodeAt(0));
      newMesh0 = null;
      if (turned.some((b) => b)) {
        newMesh0 = new THREE.Mesh(geometry(without(bin, (t) => turned[t])), newMaterial);
        newMesh0.userData.isNew = true;
        scene.add(newMesh0);
      }
      const key = (r.hide || []).join(','); // the same on every preview of a map: painting changes new faces only
      if (key !== hideKey) {
        if (mapTurned) { scene.remove(mapTurned); mapTurned.geometry.dispose(); mapTurned = null; }
        hideKey = key;
      }
      if (key && !mapTurned) {
        const hide = new Uint8Array(info.vertices / 3);
        for (const t of r.hide) hide[t] = 1;
        mapTurned = new THREE.Mesh(geometry(without(meshF32.buffer, (t) => hide[t])), material);
        scene.add(mapTurned);
      }
      shows = r.shows.split('\n').filter(Boolean).map(parseEdit);
      base = new Map((r.base || []).map(([x, z, top, bot, low, own, cut, deep]) => [`${x} ${z}`, { x, z, top, bot, low, own, cut, deep: deep ?? null }]));
      drawCuts();
      showsAt = new Map();
      for (const e of shows) if (e && !showsAt.has(tileKey(e))) showsAt.set(tileKey(e), e);
      newTiles = new Set(showsAt.keys());
      const floats = newMesh0 || mapTurned ? `\nfloating: a base under the island; a turned view draws ${turned.filter((b) => b).length} ` +
        `front faces and lids more and leaves out ${r.hide.length} map triangles (the Default View draws the game's picture)` : '';
      ui.stats.textContent = `${info.vertices / 3} map triangles, ${bin.byteLength / 108} new\n${r.stats}` + floats + (r.warning ? `\n${r.warning}` : '');
      applyToggles();
      drawPainted();
      drawPaste();
    } while (again);
  } catch (e) {
    status(String(e));
  } finally {
    inflight = false;
  }
}

async function save() {
  if (!canSave() || !dirty) return;
  try {
    const file = await fetchOk(`/api/map/${info.name}/edits`, 'text', { method: 'PUT', body: editsText() });
    const kept = edits.size || cuts.size || done || holes !== null;
    editsFile = { ...editsFile, file, exists: !!kept };
    const map = maps.find((m) => m.name === info.name).map;
    for (const m of maps) {
      if (m.map === map) Object.assign(m, { edits: edits.size + cuts.size, done, holes, file: kept ? file : null });
    }
    setDirty(false);
    status(kept ? `Saved ${edits.size} painted tiles${cutsNote()}${marksNote()} to mod/edits/${file}${sharedNote(sharedWith(info.name))}`
      : `No painted tiles or marks: mod/edits/${file} removed`);
  } catch (e) {
    status(`Not saved: ${e}`);
  }
}

// ---- undo ----

const undoStack = [], redoStack = [];
const snapshot = () => [...[...edits.values()].map(formatEdit), ...[...cuts].map(([key, c]) => formatCut(key, c))].sort().join('\n');
function restore(text) {
  const lines = text.split('\n').filter(Boolean);
  edits = new Map(lines.filter((l) => !parseCut(l)).map(parseEdit).map((e) => [tileKey(e), e]));
  cuts = new Map(lines.map(parseCut).filter(Boolean).map((c) => [c.key, { k: c.k, kind: c.kind }]));
  preview();
  drawPainted();
  setDirty(true);
}
function undo() {
  if (!undoStack.length || !canPaint()) return;
  redoStack.push(snapshot());
  restore(undoStack.pop());
}
function redo() {
  if (!redoStack.length || !canPaint()) return;
  undoStack.push(snapshot());
  restore(redoStack.pop());
}

// ---- painting ----

// What the pointer is over: the first face it hits, map or new.
const ray = new THREE.Raycaster(), mouse = new THREE.Vector2();
function aim(ev) {
  const r = renderer.domElement.getBoundingClientRect();
  mouse.set((ev.clientX - r.left) / r.width * 2 - 1, -(ev.clientY - r.top) / r.height * 2 + 1);
  ray.setFromCamera(mouse, camera);
}
function hitAt(ev) {
  if (!mapMesh) return null;
  aim(ev);
  return ray.intersectObjects([mapMesh, mapTurned, newMesh, newMesh0].filter((m) => m && m.visible), false)[0] || null;
}

function facing(n) {
  if (n.y > 0.9) return 'up';
  if (n.y < -0.9) return 'down';
  const d = [['+x', n.x], ['-x', -n.x], ['+z', n.z], ['-z', -n.z]].find(([, v]) => v > 0.9);
  return d ? d[0] : 'other';
}

// The brush the eyedropper takes from a hit face, or a reason it can't.
function pickBrush(hit) {
  if (hit.object.userData.isNew) {
    const e = shows[hit.faceIndex];
    return e ? brushFromEdit(e) : 'this new face is a backing or a lid, which has no tile of its own';
  }
  const v = meshF32, o = hit.faceIndex * 3 * STRIDE, n = new THREE.Vector3(v[o + 3], v[o + 4], v[o + 5]), p = hit.point;
  if (n.y > 0.3) return { kind: 'top', src_s: Math.floor(p.x + 1e-4), src_k: Math.floor(p.z + 1e-4), ms: 0, turns: 0 };
  const d = facing(n);
  if (d.length !== 2) return 'this face is neither a top nor a side along x or z';
  const axis = d[1] === 'x' ? 0 : 2, sign = d[0] === '+' ? 1 : -1;
  const sv = axis === 0 ? p.z : p.x;
  return { kind: 'side', src_axis: axis, src_sign: sign, src_plane: Math.round(v[o + axis] * 1024) / 1024,
    src_s: Math.floor(sv + 1e-4), src_k: Math.floor(p.y / STEP + 1e-4), ms: rightSign(axis, sign) < 0 ? 1 : 0, turns: 0 };
}

// The new tile under the pointer, if the first face hit is a new one.
function tileAt(ev) {
  const hit = hitAt(ev);
  if (!hit || !hit.object.userData.isNew) return null;
  const e = shows[hit.faceIndex];
  return e && { axis: e.axis, sign: signOf(e), plane: e.plane, s: e.s, k: e.k };
}

function setEdit(tile, e) { // e null erases; returns whether anything changed
  const key = tileKey(tile), old = edits.get(key);
  if (!e) return edits.delete(key);
  if (old && formatEdit(old) === formatEdit(e)) return false;
  edits.set(key, e);
  return true;
}

// Every new tile of the same wall (axis and plane) joined to this one by an edge.
function wallOf(tile) {
  const on = new Map();
  for (const e of shows) if (e && e.axis === tile.axis && signOf(e) === signOf(tile) && Math.abs(e.plane - tile.plane) < 2e-3) on.set(`${e.s} ${e.k}`, e);
  const seen = new Set([`${tile.s} ${tile.k}`]), todo = [tile], out = [];
  while (todo.length) {
    const t = todo.pop();
    out.push({ axis: tile.axis, sign: signOf(tile), plane: tile.plane, s: t.s, k: t.k });
    for (const [ds, dk] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const key = `${t.s + ds} ${t.k + dk}`;
      if (on.has(key) && !seen.has(key)) { seen.add(key); todo.push(on.get(key)); }
    }
  }
  return out;
}

let stroke = null; // the undo snapshot taken when a stroke began
function beginStroke() { stroke = snapshot(); }
function endStroke() {
  if (stroke === null) return;
  if (stroke !== snapshot()) { undoStack.push(stroke); redoStack.length = 0; setDirty(true); }
  stroke = null;
}

function paintAt(ev) {
  const tile = tileAt(ev);
  if (!tile) return;
  if (tool === 'brush' && !brush) { status('Pick a texture first: I (or Alt+click) on any face, or A for the atlas.'); return; }
  if (setEdit(tile, tool === 'erase' ? null : stamp(tile))) { preview(); drawPainted(); }
}

function fillAt(ev, onlyUnpainted) {
  const tile = tileAt(ev);
  if (!tile) return;
  if (!brush) { status('Pick a texture first: I (or Alt+click) on any face, or A for the atlas.'); return; }
  beginStroke();
  let n = 0;
  for (const t of wallOf(tile)) if (!(onlyUnpainted && edits.has(tileKey(t))) && setEdit(t, stamp(t))) n++;
  endStroke();
  if (n) { preview(); drawPainted(); }
  status(`Filled ${n} tiles of this wall.`);
}

function eyedrop(ev) {
  const hit = hitAt(ev);
  if (!hit) return;
  const b = pickBrush(hit);
  if (typeof b === 'string') { status(`Can't pick: ${b}.`); return; }
  setBrush(b);
  const whole = b.kind === 'rect' || isWhole(sourceTris(b));
  status(blockNote() || (whole ? 'Picked. B to paint, F to fill a wall.'
    : 'Picked, but this tile isn\'t a whole cell by one step: tiles painted with it may show gaps.'));
  if (tool === 'pick') setTool('brush');
}

// Painted tiles outlined (G), on the face side of each tile.
function tileCorners(t, lift) {
  const sa = t.axis === 0 ? 2 : 0, out = [];
  for (const [s, k] of [[0, 0], [1, 0], [1, 1], [0, 1]]) {
    const p = [0, 0, 0];
    p[t.axis] = t.plane + signOf(t) * lift, p[sa] = t.s + s, p[1] = (t.k + k) * STEP;
    out.push(new THREE.Vector3(...p));
  }
  return out;
}
function drawPainted() {
  const pts = [];
  for (const e of edits.values()) {
    const c = tileCorners(e, 0.004);
    for (let i = 0; i < 4; i++) pts.push(c[i], c[(i + 1) % 4]);
  }
  paintedLines.geometry.dispose();
  paintedLines.geometry = new THREE.BufferGeometry().setFromPoints(pts);
  paintedLines.visible = ui.painted.checked && ui.hs.checked;
  render();
}

// ---- copy and paste: a rectangle of tiles from any wall, placed on new faces ----
// Select (S) drags a rectangle of tiles on one wall, the map's own (any facing) or new faces, and
// copies it as it looks from the front: columns left to right, rows bottom to top, each tile the
// texture it shows (as the eyedropper would take it). Paste (Ctrl+V) shows the copy on the new
// faces under the pointer before a click places it; the tile under the pointer takes its bottom-left
// tile. Each pasted tile is one ordinary edit.
let selection = null; // {axis, sign, plane, s0, k0, s1, k1}: the wall and its corner tiles
let selecting = false;
let clip = null; // {cols, rows, cells: [row][col] -> {b, tris} or null, label}
let pasteAt = null; // the new tile that takes the copy's bottom-left tile
let pastePlane = null; // the last new wall under the pointer: the preview stays on it when the pointer leaves it
const selLines = new THREE.LineLoop(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ color: 0xff9020 }));
const pasteLines = new THREE.LineSegments(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ vertexColors: true, depthTest: false }));
const pasteGhost = new THREE.Mesh(new THREE.BufferGeometry(), ghostMaterial);
selLines.renderOrder = pasteLines.renderOrder = 3;
selLines.visible = pasteLines.visible = pasteGhost.visible = false;
scene.add(selLines, pasteLines, pasteGhost);

// The wall a hit face stands on: its axis, facing and plane; null for a top or a slanted face.
function wallAt(hit) {
  if (hit.object.userData.isNew) {
    const e = shows[hit.faceIndex];
    return e && { axis: e.axis, sign: signOf(e), plane: e.plane };
  }
  const v = meshF32, o = hit.faceIndex * 3 * STRIDE;
  const d = facing(new THREE.Vector3(v[o + 3], v[o + 4], v[o + 5]));
  if (d.length !== 2 || d === 'up') return null;
  const axis = d[1] === 'x' ? 0 : 2;
  return { axis, sign: d[0] === '+' ? 1 : -1, plane: Math.round(v[o + axis] * 1024) / 1024 };
}

// The tile of a wall's plane under the pointer, wherever the pointer is.
function cellOn(wall, ev) {
  aim(ev);
  const n = new THREE.Vector3();
  n.setComponent(wall.axis, 1);
  const p = ray.ray.intersectPlane(new THREE.Plane(n, -wall.plane), new THREE.Vector3());
  if (!p) return null;
  return { s: Math.floor(p.getComponent(wall.axis === 0 ? 2 : 0) + 1e-4), k: Math.floor(p.y / STEP + 1e-4) };
}

const selBox = (w) => ({ sMin: Math.min(w.s0, w.s1), sMax: Math.max(w.s0, w.s1), kMin: Math.min(w.k0, w.k1), kMax: Math.max(w.k0, w.k1) });

function drawSelection() {
  selLines.visible = !!selection && tool === 'select';
  if (selection) {
    const { sMin, sMax, kMin, kMax } = selBox(selection), sa = selection.axis === 0 ? 2 : 0;
    selLines.geometry.dispose();
    selLines.geometry = new THREE.BufferGeometry().setFromPoints([[sMin, kMin], [sMax + 1, kMin], [sMax + 1, kMax + 1], [sMin, kMax + 1]].map(([s, k]) => {
      const p = new THREE.Vector3();
      p.setComponent(selection.axis, selection.plane + selection.sign * 0.01);
      p.setComponent(sa, s);
      p.y = k * STEP;
      return p;
    }));
  }
  render();
}

// An atlas rectangle as source triangles, in the tile's own (u, v), as drawSource maps it.
function rectTris(r) {
  const at = (u, v) => [r[0] + u * (r[2] - r[0]), r[3] - v * (r[3] - r[1])];
  return [[[0, 0], [1, 0], [1, 1]], [[0, 0], [1, 1], [0, 1]]].map((l) => ({ l, uv: l.map((p) => at(...p)) }));
}
const trisOf = (b) => (b.kind === 'rect' ? rectTris(b.rect) : sourceTris(b));

// The selection, copied: each tile the texture it shows, or null where the wall has no tile.
function copySelection() {
  if (!selection) return;
  const w = selection, { sMin, sMax, kMin, kMax } = selBox(w), right = rightSign(w.axis, w.sign);
  const cols = sMax - sMin + 1, rows = kMax - kMin + 1, cells = [];
  let n = 0, partial = 0;
  for (let r = 0; r < rows; r++) {
    const row = [];
    for (let c = 0; c < cols; c++) {
      const t = { axis: w.axis, sign: w.sign, plane: w.plane, s: right > 0 ? sMin + c : sMax - c, k: kMin + r };
      let b = null;
      const shown = edits.get(tileKey(t)) || showsAt.get(tileKey(t));
      if (shown) b = brushFromEdit(shown);
      else {
        const side = { kind: 'side', src_axis: w.axis, src_sign: w.sign, src_plane: w.plane, src_s: t.s, src_k: t.k, ms: right < 0 ? 1 : 0, turns: 0 };
        if (sourceTris(side).length) b = side;
      }
      const tris = b && trisOf(b);
      row.push(b && tris.length ? { b, tris } : null);
      if (b && tris.length) { n++; if (b.kind !== 'rect' && !isWhole(tris)) partial++; }
    }
    cells.push(row);
  }
  if (!n) { status('Nothing to copy: the rectangle holds no tile of this wall.'); return; }
  clip = { cols, rows, cells, label: `${cols}×${rows} tiles from ${faceName(w.axis, w.sign)} ${num(w.plane)}` };
  drawClip();
  status(`Copied ${clip.label}${n < cols * rows ? ` (${cols * rows - n} empty, skipped when pasting)` : ''}. ` +
    (partial ? `${partial} of them aren't whole tiles and may show gaps. ` : '') + 'Ctrl+V (or Paste) to place it.');
}

// The copy drawn as it looks on the wall: tiles a cell wide and a step tall.
function drawClip() {
  ui.clipRow.hidden = !clip;
  if (!clip) return;
  const P = Math.max(6, Math.min(32, Math.floor(200 / clip.cols))), H = Math.max(3, Math.round(P * STEP));
  const cv = ui.clipCanvas, g = cv.getContext('2d'), one = document.createElement('canvas');
  cv.width = clip.cols * P, cv.height = clip.rows * H;
  cv.style.width = `${cv.width}px`, cv.style.height = `${cv.height}px`;
  one.width = one.height = 32;
  g.imageSmoothingEnabled = false;
  clip.cells.forEach((row, r) => row.forEach((cell, c) => {
    if (!cell) return;
    drawSource(one, cell.b, cell.b.kind === 'rect' ? null : cell.tris);
    g.drawImage(one, c * P, (clip.rows - 1 - r) * H, P, H);
  }));
  ui.clipLabel.textContent = clip.label;
}

// On a map with the same mesh (another variant) the copy still names the same tiles; elsewhere it is dropped.
function keepClip(sameMesh) {
  selection = pasteAt = pastePlane = null;
  selecting = false;
  if (!sameMesh) clip = null;
  refreshClip();
  drawClip();
  if (tool === 'paste' && !clip) setTool('select');
  drawSelection();
  drawPaste();
}
// The copy's textures come from the map just loaded: a variant may have other UVs.
function refreshClip() {
  if (!clip) return;
  for (const row of clip.cells) for (const cell of row) if (cell) cell.tris = trisOf(cell.b);
  drawClip();
}

// Mirrored left to right, as a whole and each tile.
function mirrorClip() {
  if (!clip) return;
  clip.cells = clip.cells.map((row) => row.slice().reverse().map((c) => c && { ...c, b: { ...c.b, ms: c.b.ms ^ 1 } }));
  clip.label = clip.label.endsWith(', mirrored') ? clip.label.slice(0, -10) : clip.label + ', mirrored';
  drawClip();
  drawPaste(true);
}

// The new tile a copied tile lands on, with the copy's bottom-left tile at a.
function pasteTile(a, r, c) {
  return { axis: a.axis, sign: signOf(a), plane: a.plane, s: rightSign(a.axis, signOf(a)) > 0 ? a.s + c : a.s - c, k: a.k + r };
}

// The new tile under the pointer, or the tile of the last new wall it was over.
function pasteTargetAt(ev) {
  const hit = hitAt(ev);
  if (hit && hit.object.userData.isNew && shows[hit.faceIndex]) {
    const e = shows[hit.faceIndex];
    pastePlane = { axis: e.axis, sign: signOf(e), plane: e.plane };
    return { axis: e.axis, sign: signOf(e), plane: e.plane, s: e.s, k: e.k };
  }
  const c = pastePlane && cellOn(pastePlane, ev);
  return c && { axis: pastePlane.axis, sign: pastePlane.sign, plane: pastePlane.plane, ...c };
}

// A source triangle cut to its tile (the unit square of its own u, v): points [u, v, atlas u, atlas v].
function clipToTile(t) {
  let poly = t.l.map((p, i) => [p[0], p[1], t.uv[i][0], t.uv[i][1]]);
  for (const [i, edge] of [[0, 0], [0, 1], [1, 0], [1, 1]]) {
    const inside = (p) => (edge ? p[i] <= 1 : p[i] >= 0);
    const out = [];
    poly.forEach((a, j) => {
      const b = poly[(j + 1) % poly.length];
      if (inside(a)) out.push(a);
      if (inside(a) !== inside(b)) { const f = (edge - a[i]) / (b[i] - a[i]); out.push(a.map((x, m) => x + f * (b[m] - x))); }
    });
    poly = out;
    if (poly.length < 3) return [];
  }
  return poly;
}

// brushMap the other way: a point of the source's own (u, v) to the tile as seen (u right, v up).
function brushUnmap(b, u, v) {
  for (let i = 0; i < (b.turns & 3); i++) [u, v] = [1 - v, u];
  return [b.ms ? 1 - u : u, v];
}

// The preview: the copy's textures on the new tiles it would paint, outlined green; its tiles that
// find no new face outlined red (they are skipped). announce: say on the status line what would happen.
function drawPaste(announce) {
  pasteGhost.visible = pasteLines.visible = false;
  if (tool !== 'paste' || !clip || !pasteAt) { render(); return; }
  const pos = [], uv = [], lines = [], cols = [];
  let fit = 0, miss = 0, over = 0;
  const sa = pasteAt.axis === 0 ? 2 : 0, right = rightSign(pasteAt.axis, signOf(pasteAt));
  clip.cells.forEach((row, r) => row.forEach((cell, c) => {
    if (!cell) return;
    const t = pasteTile(pasteAt, r, c), ok = newTiles.has(tileKey(t));
    const corner = tileCorners(t, 0.012), col = ok ? [0.3, 1, 0.4] : [1, 0.25, 0.2];
    for (let i = 0; i < 4; i++) { lines.push(corner[i], corner[(i + 1) % 4]); cols.push(...col, ...col); }
    if (!ok) { miss++; return; }
    fit++;
    if (edits.has(tileKey(t))) over++;
    for (const tri of cell.tris) {
      const poly = clipToTile(tri);
      for (let i = 1; i + 1 < poly.length; i++) {
        for (const p of [poly[0], poly[i], poly[i + 1]]) {
          const [u, v] = brushUnmap(cell.b, p[0], p[1]), w = [0, 0, 0];
          w[pasteAt.axis] = t.plane + signOf(t) * 0.004, w[sa] = right > 0 ? t.s + u : t.s + 1 - u, w[1] = (t.k + v) * STEP;
          pos.push(...w);
          uv.push(p[2], p[3]);
        }
      }
    }
  }));
  pasteLines.geometry.dispose();
  pasteLines.geometry = new THREE.BufferGeometry().setFromPoints(lines);
  pasteLines.geometry.setAttribute('color', new THREE.Float32BufferAttribute(cols, 3));
  pasteGhost.geometry.dispose();
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2));
  g.setAttribute('bgra', new THREE.Uint8BufferAttribute(new Uint8Array(pos.length / 3 * 4).fill(128), 4, true));
  pasteGhost.geometry = g;
  pasteGhost.visible = pasteLines.visible = true;
  if (announce) status(`Paste ${clip.label}: ${fit} tiles fit here${over ? ` (${over} already painted)` : ''}` +
    (miss ? `, ${miss} find no new face (red, skipped)` : '') + '. Click to place; Shift+click: only unpainted tiles. M mirrors, Esc stops.');
  render();
}

function pasteHover(ev) {
  const a = pasteTargetAt(ev);
  if (a && pasteAt && tileKey(a) === tileKey(pasteAt)) return;
  pasteAt = a;
  drawPaste(true);
}

function pasteNow(ev) {
  pasteAt = pasteTargetAt(ev);
  if (!clip || !pasteAt) return;
  beginStroke();
  let n = 0, miss = 0, kept = 0;
  clip.cells.forEach((row, r) => row.forEach((cell, c) => {
    if (!cell) return;
    const t = pasteTile(pasteAt, r, c);
    if (!newTiles.has(tileKey(t))) { miss++; return; }
    if (ev.shiftKey && edits.has(tileKey(t))) { kept++; return; }
    if (setEdit(t, stamp(t, cell.b, false))) n++;
  }));
  endStroke();
  if (n) { preview(); drawPainted(); }
  drawPaste();
  status(`Pasted ${n} tiles` + (kept ? `, kept ${kept} painted ones` : '') + (miss ? `, skipped ${miss} with no new face` : '') +
    '. Ctrl+Z takes it back.');
}

function startPaste() {
  if (!clip) { status('Nothing copied yet: drag a rectangle with Select (S) first.'); return; }
  setTool('paste');
}

// ---- ticket 48: the base tool (U): cut blocks of a floating map's base ----
// A block is the base under one cell. A cut raises its underside to a whole step, never higher than
// the least thickness the generator keeps under the cell's top (base.low); the generator closes
// whatever a cut opens. Click a top: the block as thin as it may be. Click a side or the underside:
// the block ends above that step. Dragging goes on over more cells at the same level (from a top:
// each as thin as it may be). Shift: the blocks go back to the generator's base.
// Ticket 60, on the twelve sky maps (footMap): the cuts go through the game's own sides too (turned
// views only), and Ctrl deepens: Ctrl+click a side or an underside takes the block one step deeper,
// Ctrl+click a top takes it down to the game's own side's foot (as the Default View shows it). A drag
// goes on at the same level (from a top: each cell to its own foot). Never below the map's lowest point.
const cutLines = new THREE.LineSegments(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ color: 0xff50d0 }));
const deepLines = new THREE.LineSegments(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ color: 0x40e0ff }));
const cutAim = new THREE.LineSegments(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ color: 0xffff00, depthTest: false }));
cutAim.renderOrder = 3;
cutAim.visible = false;
scene.add(cutLines, deepLines, cutAim);
let baseStroke = null; // while dragging: {mode: 'cut' | 'deep' | 'restore', thin, own, k}

// The edges of a cell's box from height step lo to hi, as line pairs (a square when lo == hi).
function boxEdges(x, z, lo, hi, inset) {
  const a = [[x + inset, z + inset], [x + 1 - inset, z + inset], [x + 1 - inset, z + 1 - inset], [x + inset, z + 1 - inset]];
  const out = [];
  for (const y of lo === hi ? [lo] : [lo, hi])
    for (let i = 0; i < 4; i++) out.push(new THREE.Vector3(a[i][0], y * STEP, a[i][1]), new THREE.Vector3(a[(i + 1) % 4][0], y * STEP, a[(i + 1) % 4][1]));
  if (lo !== hi) for (const [px, pz] of a) out.push(new THREE.Vector3(px, lo * STEP, pz), new THREE.Vector3(px, hi * STEP, pz));
  return out;
}

// The cut blocks outlined (with G): a square at each one's new underside, pink where it was cut,
// light blue where it was deepened (ticket 60).
function drawCuts() {
  const pts = [], deep = [];
  for (const key of cuts.keys()) {
    const c = base.get(key);
    if (c && c.cut > c.bot + 1e-3) pts.push(...boxEdges(c.x, c.z, c.cut - 0.02, c.cut - 0.02, 0.03));
    if (c && c.cut < c.bot - 1e-3) deep.push(...boxEdges(c.x, c.z, c.cut - 0.02, c.cut - 0.02, 0.03));
  }
  for (const [l, p] of [[cutLines, pts], [deepLines, deep]]) {
    l.geometry.dispose();
    l.geometry = new THREE.BufferGeometry().setFromPoints(p);
    l.visible = ui.painted.checked && ui.hs.checked;
  }
  render();
}

// Where a cell's block ends now, in steps, with the cuts as the page holds them (a base line below the
// generator's underside changes nothing, ticket 48; a foot line sets it, ticket 60).
function endOf(c, key) {
  const e = cuts.get(key);
  if (!e) return c.bot;
  return e.kind === 'base' ? Math.max(c.bot, Math.min(e.k, c.low)) : Math.max(c.deep ?? -Infinity, Math.min(e.k, Math.max(c.low, c.bot)));
}

// What the base tool would do under the pointer: the cell, and the step its block would end at
// (null: give it back; undefined: nothing changes). stroke: the drag going on, if any.
function baseTarget(ev, stroke) {
  const hit = hitAt(ev);
  if (!hit) return null;
  const n = new THREE.Vector3().fromBufferAttribute(hit.object.geometry.attributes.normal, 3 * hit.faceIndex);
  const q = hit.point.clone().addScaledVector(n, -0.01); // into the block the face belongs to
  const key = `${Math.floor(q.x)} ${Math.floor(q.z)}`, c = base.get(key);
  if (!c) return null;
  const feet = footMap(), end = endOf(c, key), thin = n.y > 0.5;
  const mode = stroke ? stroke.mode : ev.shiftKey ? 'restore' : (ev.ctrlKey || deepTool) && feet ? 'deep' : 'cut';
  const thinnest = Math.floor(c.low + 1e-3), deepest = feet ? Math.ceil(c.deep - 1e-3) : null;
  const own = c.own !== null && c.own !== undefined ? Math.floor(c.own + 1e-3) : null;
  const same = (k) => Math.abs(k - c.bot) < 1e-3;
  let k;
  if (mode === 'restore') k = null;
  else if (mode === 'deep') { // ticket 60: deeper only
    if (stroke) k = stroke.own ? own : stroke.k;
    else k = thin && own !== null && own < end - 1e-3 ? own : Math.ceil(end - 1e-3) - 1;
    if (k !== null && k !== undefined) k = Math.max(k, deepest);
    k = k === null || k === undefined || k >= end - 1e-3 ? undefined : same(k) ? null : k;
  } else {
    if (stroke) k = stroke.thin ? thinnest : Math.min(stroke.k, thinnest);
    else k = thin ? thinnest : Math.min(Math.floor(hit.point.y / STEP + 1e-4) + 1, thinnest);
    if (!feet) { if (k <= c.bot + 1e-3) k = null; } // ticket 48, as before
    else if (same(k)) k = null;
    else if (k < c.bot) k = k > end + 1e-3 ? k : undefined; // a cut takes a deepened block back up, never down
  }
  return { c, key, k, thin, mode, own: mode === 'deep' && thin && own !== null && own < end - 1e-3 };
}

function baseNote(t) {
  const c = t.c, now = cuts.get(t.key), end = endOf(c, t.key);
  const where = `cell ${c.x},${c.z}: top at step ${num(c.top)}, block from step ${num(end)}` +
    (now !== undefined ? ` (${end > c.bot + 1e-3 ? 'cut' : end < c.bot - 1e-3 ? 'deepened' : 'edited'}; the generator's base: ${num(c.bot)})` : '') +
    (c.own !== null && c.own !== undefined ? `; the game's own side to step ${num(c.own)}` : '');
  const more = footMap() ? '; Ctrl+click deepens it' : '';
  if (t.k === null) return `${where}\n${now !== undefined ? 'click gives the block back to the generator\'s base' : 'nothing to change here'}`;
  if (t.k === undefined) return `${where}\n${t.mode === 'deep' ? 'it goes no deeper (the map\'s lowest point, or the drag\'s level)' : 'nothing to cut here' + more}`;
  const how = t.k >= Math.floor(c.low + 1e-3) ? ' (as thin as it may be)' : t.k <= Math.ceil((c.deep ?? -1e9) - 1e-3) ? ' (as deep as it may go)'
    : c.own !== null && c.own !== undefined && t.k === Math.floor(c.own + 1e-3) && t.mode === 'deep' ? ' (the game\'s own foot)' : '';
  return `${where}\nclick: the block ends at step ${t.k}${how}; Shift+click gives it back` + (t.mode === 'cut' ? more : '');
}

function baseHover(ev) {
  const t = baseTarget(ev, baseStroke);
  cutAim.visible = false;
  if (t) {
    const from = endOf(t.c, t.key), to = t.k === null ? t.c.bot : t.k === undefined ? from : t.k;
    if (to !== from) {
      cutAim.geometry.dispose();
      cutAim.geometry = new THREE.BufferGeometry().setFromPoints(boxEdges(t.c.x, t.c.z, Math.min(from, to), Math.max(from, to), 0.01));
      cutAim.material.color.set(to > from ? 0xffff00 : 0x40e0ff); // yellow: taken away; light blue: added (ticket 60)
      cutAim.visible = true;
    }
    ui.pick.textContent = baseNote(t);
  }
  render();
}

// One cell under the pointer cut, deepened or given back; returns whether anything changed.
function baseAt(ev) {
  const t = baseTarget(ev, baseStroke);
  if (!t || t.k === undefined) return false;
  const now = cuts.get(t.key);
  if (t.k === null) {
    if (now === undefined) return false;
    cuts.delete(t.key);
  } else {
    const kind = footMap() ? 'foot' : 'base'; // ticket 60: a foot line on the sky maps
    if (now && now.k === t.k && now.kind === kind) return false;
    cuts.set(t.key, { k: t.k, kind });
  }
  preview();
  drawCuts();
  return true;
}

function baseDown(ev) {
  if (!base.size) { status('This map doesn\'t float: it has no base to cut (only floating maps do, ticket 34).'); return; }
  if ((ev.ctrlKey || deepTool) && !footMap()) { status('Deepen works on the twelve sky maps only (bg111_01 to bg111_12, ticket 60).'); return; }
  const t = baseTarget(ev, null);
  if (!t) { status('Click a block of the base: a top, a side or an underside of a cell the base is under.'); return; }
  baseStroke = { mode: t.mode === 'cut' && t.k === null ? 'restore' : t.mode, thin: t.thin, own: t.own, k: t.k };
  beginStroke();
  painting = true;
  renderer.domElement.setPointerCapture(ev.pointerId);
  baseAt(ev);
}

function setTool(t) {
  const deep = t === 'deepen'; // the Deepen button is the base tool with Ctrl held
  if (deep) {
    if (!footMap()) { status('Deepen works on the twelve sky maps only (bg111_01 to bg111_12, ticket 60).'); return; }
    t = 'base';
  }
  if (t === 'paste' && !clip) {
    status('Nothing copied yet: drag a rectangle with Select (S) first.');
    t = 'select';
  }
  if (t !== 'view' && t !== 'select' && !canPaint()) {
    status(editsBroken || 'Painting works on today\'s generator only (Rules).');
    t = 'view';
  }
  if (t === 'select' && tool !== 'select') status('Select: drag a rectangle of tiles on any wall, the map\'s own or new faces, to copy it.');
  if (t === 'base' && deep && !(tool === 'base' && deepTool)) status('Deepen: click a top to take its block down to the game\'s own foot, ' +
    'or a side or the underside to deepen it a step; drag for more cells; Shift+click gives blocks back. Turn the view (Q / E) to see the base.');
  else if (t === 'base' && (tool !== 'base' || deepTool)) status(base.size ? 'Base: click a top to make its block as thin as it may be, or a side or the underside to end ' +
    'the block above that step; drag to go on over more cells; Shift+click gives blocks back. ' +
    (footMap() ? 'Ctrl+click a side or the underside deepens it a step, Ctrl+click a top takes it down to the game\'s own foot. ' : '') +
    'Turn the view (Q / E) to see the base.'
    : 'Base: this map doesn\'t float, so it has no base to cut.');
  if (t !== 'base') { cutAim.visible = false; baseStroke = null; }
  tool = t;
  deepTool = deep && t === 'base';
  drawSelection();
  drawPaste();
  const on = deepTool ? 'deepen' : t;
  for (const b of document.querySelectorAll('[data-tool]')) b.classList.toggle('on', b.dataset.tool === on);
  // painting tools take the left button; then the right button turns (Shift+right pans)
  controls.mouseButtons = t === 'view' ? { LEFT: THREE.MOUSE.ROTATE, MIDDLE: THREE.MOUSE.DOLLY, RIGHT: THREE.MOUSE.PAN }
    : { LEFT: -1, MIDDLE: THREE.MOUSE.DOLLY, RIGHT: THREE.MOUSE.ROTATE };
  renderer.domElement.style.cursor = t === 'view' ? '' : 'crosshair';
}

// ---- the atlas picker: drag a rectangle of the map's texture sheet ----

let atlasZoom = 0.25, atlasDrag = null;
function drawAtlas() {
  const cv = ui.atlasCanvas;
  if (!atlasImage || ui.side.dataset.tab !== 'atlas') return;
  cv.style.width = `${AW * atlasZoom}px`;
  const g = cv.getContext('2d');
  g.drawImage(atlasImage, 0, 0);
  const r = atlasDrag || (brush && brush.kind === 'rect' ? brush.rect.map((x, i) => x * (i % 2 ? AH : AW)) : null);
  if (r) {
    g.lineWidth = 3 / atlasZoom;
    g.strokeStyle = '#ff0';
    g.strokeRect(Math.min(r[0], r[2]), Math.min(r[1], r[3]), Math.abs(r[2] - r[0]), Math.abs(r[3] - r[1]));
  }
}
function atlasTexel(ev) {
  const b = ui.atlasCanvas.getBoundingClientRect();
  return [Math.round((ev.clientX - b.left) / b.width * AW), Math.round((ev.clientY - b.top) / b.height * AH)];
}
ui.atlasCanvas.addEventListener('pointerdown', (ev) => {
  const p = atlasTexel(ev);
  atlasDrag = [p[0], p[1], p[0], p[1]];
  ui.atlasCanvas.setPointerCapture(ev.pointerId);
});
ui.atlasCanvas.addEventListener('pointermove', (ev) => {
  const p = atlasTexel(ev);
  ui.pick.textContent = `atlas texel ${p[0]}, ${p[1]}`;
  if (!atlasDrag) return;
  atlasDrag[2] = p[0], atlasDrag[3] = p[1];
  drawAtlas();
});
ui.atlasCanvas.addEventListener('pointerup', () => {
  if (!atlasDrag) return;
  const [x0, y0, x1, y1] = atlasDrag;
  atlasDrag = null;
  if (Math.abs(x1 - x0) < 2 || Math.abs(y1 - y0) < 2) { drawAtlas(); return; }
  setBrush({ kind: 'rect', rect: [Math.min(x0, x1) / AW, Math.min(y0, y1) / AH, Math.max(x0, x1) / AW, Math.max(y0, y1) / AH], ms: 0, turns: 0 });
  if (tool === 'view' || tool === 'pick' || tool === 'erase') setTool('brush');
  status('Atlas rectangle picked. B to paint, F to fill a wall.');
});

// ---- the tile pane: every whole tile of the map, one per distinct texture ----

// A source's identity, for marking the picked tile in the pane.
const sourceKey = (b) => b.kind === 'rect' ? `rect ${b.rect.map(num).join(' ')}`
  : b.kind === 'top' ? `top ${b.src_s} ${b.src_k}` : `side ${faceName(b.src_axis, b.src_sign)} ${num(b.src_plane)} ${b.src_s} ${b.src_k}`;

// A tile is whole if its triangles stay inside its cell and step and cover it.
function isWhole(tris) {
  let area = 0;
  for (const t of tris) {
    const [a, b, c] = t.l;
    if (t.l.some((p) => p[0] < -1e-3 || p[0] > 1 + 1e-3 || p[1] < -1e-3 || p[1] > 1 + 1e-3)) return false;
    area += Math.abs((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])) / 2;
  }
  return Math.abs(area - 1) < 0.01;
}

let tileList = [];
function buildTiles() {
  const v = meshF32, groups = new Map();
  for (let t = 0; t < v.length / (3 * STRIDE); t++) {
    const o = t * 3 * STRIDE, n = new THREE.Vector3(v[o + 3], v[o + 4], v[o + 5]);
    const c = [0, 1, 2].map((k) => (v[o + k] + v[o + STRIDE + k] + v[o + 2 * STRIDE + k]) / 3);
    let b;
    if (n.y > 0.3) b = { kind: 'top', src_s: Math.floor(c[0]), src_k: Math.floor(c[2]), ms: 0, turns: 0 };
    else {
      const d = facing(n);
      if (d.length !== 2) continue;
      const axis = d[1] === 'x' ? 0 : 2, sign = d[0] === '+' ? 1 : -1;
      b = { kind: 'side', src_axis: axis, src_sign: sign, src_plane: Math.round(v[o + axis] * 1024) / 1024,
        src_s: Math.floor(axis === 0 ? c[2] : c[0]), src_k: Math.floor(c[1] / STEP), ms: rightSign(axis, sign) < 0 ? 1 : 0, turns: 0 };
    }
    const key = sourceKey(b);
    if (!groups.has(key)) groups.set(key, b);
  }
  // one entry per distinct look: the texture patches and where they lie on the tile
  const looks = new Map();
  for (const b of groups.values()) {
    const tris = sourceTris(b);
    if (!isWhole(tris)) continue;
    const look = b.kind + ' ' + tris.map((t) => t.l.map((p, i) => `${p.map((x) => Math.round(x * 20)).join(',')}:${t.uv[i].map((x) => Math.round(x * 8192)).join(',')}`).sort().join(';')).sort().join('|');
    const had = looks.get(look);
    if (had) had.count++;
    else looks.set(look, { b, tris, count: 1 });
  }
  tileList = [...looks.values()].sort((a, b) => (a.b.kind === b.b.kind ? 0 : a.b.kind === 'side' ? -1 : 1) || b.count - a.count);
  ui.tiles.textContent = '';
  for (const kind of ['side', 'top']) {
    const list = tileList.filter((t) => t.b.kind === kind);
    const h = document.createElement('div');
    h.className = 'group';
    h.textContent = `${kind === 'side' ? 'Sides' : 'Tops'} (${list.length}), most used first`;
    ui.tiles.append(h);
    for (const t of list) {
      const cv = document.createElement('canvas');
      cv.width = cv.height = 40;
      cv.dataset.key = sourceKey(t.b);
      cv.title = `${brushLabel(t.b)}; on ${t.count} tile${t.count > 1 ? 's' : ''} of the map`;
      drawSource(cv, t.b, t.tris);
      cv.onclick = () => {
        setBrush({ ...t.b });
        if (tool !== 'brush' && tool !== 'fill') setTool('brush');
        status(blockNote() || 'Tile picked. Paint with the brush (B) or fill a wall (F).');
      };
      ui.tiles.append(cv);
    }
  }
  setBrush(brush);
}

function setTab(tab) {
  ui.side.dataset.tab = tab;
  for (const b of document.querySelectorAll('[data-tab]')) b.classList.toggle('on', b.dataset.tab === tab);
  drawAtlas();
}

// ---- the map browser: one card per map (variants with the same mesh share it, and so do the meshes
// of one map in same-maps.txt), with a picture, its painted tiles and the done mark ----

function showMaps(on) {
  ui.mapsPane.hidden = !on;
  if (on) { drawMaps(); ui.mapFilter.focus(); }
}

function drawMaps() {
  if (ui.mapsPane.hidden) return;
  const f = ui.mapFilter.value.trim().toLowerCase(), want = ui.mapShow.value;
  const byMap = new Map(); // the map's first mesh key -> its map files, in order
  for (const m of maps) byMap.set(m.map, [...(byMap.get(m.map) || []), m]);
  const all = [...byMap.values()].map((g) => { // its first mesh first, then the others as same-maps.txt lists them
    const order = [...new Set(g.map((m) => m.key))].sort((a, b) => (a === g[0].map ? -1 : b === g[0].map ? 1 : 0));
    return order.flatMap((k) => g.filter((m) => m.key === k));
  });
  // maps that are no Battle's (not-battles.txt, ticket 23) are left out unless "show all" is on.
  // Story rooms never come: the server leaves them out (ticket 42).
  const battles = all.filter((g) => g[0].notBattle == null), pool = ui.mapAll.checked ? all : battles;
  const shown = pool.filter((g) => g.some((m) => m.name.toLowerCase().includes(f)) &&
    (want === 'all' || (want === 'holes' ? g[0].holes != null : (want === 'done') === g[0].done)));
  // The count is over the battle maps only, with or without "show all", each card once: a card is one
  // map, with its variants and its other meshes (same-maps.txt), painted once in one edits file (ticket 42).
  const isDone = battles.filter((g) => g[0].done).length, painted = battles.filter((g) => g[0].edits).length;
  const withHoles = battles.filter((g) => g[0].holes != null).length;
  const others = all.length - battles.length;
  // the share done, to the nearest percent, but 100% only when every battle map is done
  const pct = battles.length ? Math.min(Math.round((100 * isDone) / battles.length), isDone < battles.length ? 99 : 100) : 0;
  const count = $('mapCount'), share = document.createElement('b');
  share.textContent = `${pct}% done`;
  share.title = `${isDone} of ${battles.length} battle maps marked done; story rooms and the maps "show all" brings back are not counted`;
  count.textContent = `${shown.length} shown. ${battles.length} battle maps (${others} others ` +
    (ui.mapAll.checked ? 'shown, not counted' : 'hidden') +
    `): ${isDone} done, ${painted} with painted tiles, ${withHoles} with holes. `;
  count.append(share);
  ui.mapGrid.textContent = '';
  for (const g of shown) {
    const here = info && g.find((m) => m.name === info.name);
    const first = here || g[0];
    const card = document.createElement('div');
    card.className = 'card' + (here ? ' current' : '');
    const img = document.createElement('img');
    img.loading = 'lazy';
    img.src = `/api/map/${first.name}/thumb.png`;
    img.alt = '';
    const name = document.createElement('div');
    name.className = 'cardName';
    name.textContent = g[0].name;
    card.append(img, name);
    if (g.length > 1) {
      const vs = document.createElement('div');
      vs.className = 'variants';
      const several = g[0].meshes > 1;
      vs.append(several ? 'Same map: ' : 'Same mesh: ');
      const base = g[0].name.replace(/_t\d+$/, ''), short = g.every((m) => /_t\d+$/.test(m.name) && m.name.startsWith(base + '_t'));
      g.forEach((m, i) => {
        if (i && m.key !== g[i - 1].key) vs.append(' · '); // the next mesh of the same map
        const b = document.createElement('button');
        b.textContent = short ? m.name.slice(base.length + 1) : m.name;
        b.title = `open ${m.name}` + (several ? ` (mesh ${m.key}; the dots part the meshes)` : '');
        b.classList.toggle('on', m === here);
        b.onclick = (ev) => { ev.stopPropagation(); goMap(m.name); };
        vs.append(b);
      });
      card.append(vs);
    }
    const badge = document.createElement('div');
    const unsaved = dirty && here;
    const m = g[0];
    badge.className = 'badge ' + (unsaved ? 'unsaved' : m.done ? 'done' : m.edits ? 'saved' : 'none');
    badge.textContent = unsaved ? 'unsaved changes' : (m.done ? 'done' : '') + (m.done && m.edits ? ', ' : '') +
      (m.edits ? `${m.edits} painted tiles` : m.done ? '' : 'not painted');
    if (m.holes != null && !unsaved) {
      const h = document.createElement('div');
      h.className = 'holes';
      h.textContent = 'holes' + (m.holes ? ': ' + m.holes : '');
      badge.append(h);
    }
    card.append(badge);
    if (m.notBattle != null) {
      const nb = document.createElement('div');
      nb.className = 'notBattle';
      nb.textContent = 'not a battle' + (m.notBattle ? ': ' + m.notBattle : '');
      card.append(nb);
    }
    card.onclick = () => goMap(first.name);
    ui.mapGrid.append(card);
  }
}

// ---- view ----

function setFilter(tex) {
  tex.minFilter = tex.magFilter = ui.nearest.checked ? THREE.NearestFilter : THREE.LinearFilter;
  tex.needsUpdate = true;
}

function applyToggles() {
  if (!mapMesh || !newMesh) return;
  material.side = newMaterial.side = ui.cull.checked ? side : THREE.DoubleSide;
  material.needsUpdate = newMaterial.needsUpdate = true;
  paintedLines.visible = ui.painted.checked && ui.hs.checked;
  cutLines.visible = ui.painted.checked && ui.hs.checked;
  newMaterial.uniforms.tint.value = ui.tint.checked ? 0.55 : 0;
  render();
}

// Look at the map along the game's Default View turned by a Yaw Offset.
function gameView(yaw) {
  const bb = mapMesh.geometry.boundingBox, s = mapMesh.geometry.boundingSphere;
  const target = new THREE.Vector3((bb.min.x + bb.max.x) / 2, (bb.min.y + bb.max.y) / 2, (bb.min.z + bb.max.z) / 2);
  const f = F0.clone().applyAxisAngle(new THREE.Vector3(0, 1, 0), THREE.MathUtils.degToRad(yaw));
  const dist = s.radius / Math.sin(THREE.MathUtils.degToRad(persp.fov / 2)) * 1.05;
  frame = s.radius * 1.05;
  controls.target.copy(target);
  for (const c of [ortho, persp]) {
    c.position.copy(target).addScaledVector(f, -dist);
    c.up.set(0, 1, 0);
    c.zoom = 1;
  }
  resize();
  controls.update();
  render();
}

// Swap cameras, keeping the view direction and roughly the framing.
function setCamera(p) {
  const next = p ? persp : ortho;
  if (next === camera) return;
  const off = camera.position.clone().sub(controls.target);
  if (p) off.setLength(frame / ortho.zoom / Math.sin(THREE.MathUtils.degToRad(persp.fov / 2)));
  else ortho.zoom = frame / (off.length() * Math.sin(THREE.MathUtils.degToRad(persp.fov / 2)));
  next.position.copy(controls.target).add(off);
  next.up.set(0, 1, 0);
  next.quaternion.copy(camera.quaternion);
  camera = controls.object = next;
  controls.update();
  resize();
}

function quarterTurn(dir) {
  const off = camera.position.clone().sub(controls.target);
  off.applyAxisAngle(new THREE.Vector3(0, 1, 0), dir * Math.PI / 2);
  camera.position.copy(controls.target).add(off);
  controls.update();
}

// Whether the camera looks along another horizontal direction than the Default View's: the mod's
// turned view, where a floating map's base shows whole (ticket 34).
function turnedView() {
  const d = controls.target.clone().sub(camera.position);
  const a = Math.atan2(d.x, d.z) - Math.atan2(F0.x, F0.z);
  return Math.abs(Math.atan2(Math.sin(a), Math.cos(a))) > THREE.MathUtils.degToRad(0.5);
}

function render() {
  if (mapMesh && newMesh) { // the view the mod would draw (ticket 34); without Hidden Sides, the game's map
    const turned = ui.hs.checked && turnedView();
    mapMesh.visible = !(turned && mapTurned);
    if (mapTurned) mapTurned.visible = turned;
    newMesh.visible = ui.hs.checked && (turned || !newMesh0);
    if (newMesh0) newMesh0.visible = ui.hs.checked && !turned;
  }
  renderer.render(scene, camera);
}

let frame = 10; // half the height the ortho camera shows at zoom 1
function resize() {
  const w = $('view').clientWidth, h = $('view').clientHeight, a = w / h;
  renderer.setSize(w, h);
  persp.aspect = a;
  ortho.top = frame, ortho.bottom = -frame, ortho.left = -frame * a, ortho.right = frame * a;
  for (const c of [ortho, persp]) c.updateProjectionMatrix();
  render();
}

// The hover readout: what is under the pointer, and the tile a brush would paint.
function hover(ev) {
  const hit = hitAt(ev);
  if (!hit) {
    ui.pick.textContent = '';
    if (outline.visible) { outline.visible = false; render(); }
    return;
  }
  const g = hit.object.geometry, pos = g.attributes.position, nrm = g.attributes.normal;
  const t = hit.faceIndex, n = new THREE.Vector3().fromBufferAttribute(nrm, 3 * t), p = hit.point;
  let text, pts;
  if (hit.object.userData.isNew) {
    const e = shows[t];
    const painted = e && edits.get(tileKey(e));
    if (!e) {
      ui.pick.textContent = `new face, facing ${facing(n)}: a floating map's backing or lid (ticket 34), which has no tile of its own`;
      if (outline.visible) { outline.visible = false; render(); }
      return;
    }
    text = `new face, tile ${faceName(e.axis, signOf(e))} plane ${num(e.plane)}, cell ${e.s}, step ${e.k}\n` +
      `${painted ? 'painted' : 'generator'}: ${formatEdit(e).split(' ').slice(4).join(' ')}`;
    pts = tileCorners(e, 0.006);
  } else {
    const d = facing(n);
    let where;
    if (d === '+x' || d === '-x') where = `plane x=${num(p.x)}  cell z ${Math.floor(p.z)}  step ${Math.floor(p.y / STEP + 1e-4)}`;
    else if (d === '+z' || d === '-z') where = `plane z=${num(p.z)}  cell x ${Math.floor(p.x)}  step ${Math.floor(p.y / STEP + 1e-4)}`;
    else where = `cell ${Math.floor(p.x)},${Math.floor(p.z)}  height ${(p.y / STEP).toFixed(2)} steps`;
    text = `map face ${t}, facing ${d}\n${where}`;
    pts = [0, 1, 2].map((i) => new THREE.Vector3().fromBufferAttribute(pos, 3 * t + i).addScaledVector(n, 0.005));
  }
  ui.pick.textContent = `${text}\nuv ${hit.uv.x.toFixed(4)} ${hit.uv.y.toFixed(4)}  (texel ${Math.floor((hit.uv.x - Math.floor(hit.uv.x)) * AW)}, ${Math.floor((hit.uv.y - Math.floor(hit.uv.y)) * AH)})`;
  outline.geometry.dispose(); // setFromPoints reuses a buffer of the old length: a tile has 4 corners, a triangle 3
  outline.geometry = new THREE.BufferGeometry().setFromPoints(pts);
  outline.visible = true;
  render();
}

// ---- input ----

let painting = false;
renderer.domElement.addEventListener('pointerdown', (ev) => {
  if (ev.button !== 0 || tool === 'view') return;
  if (tool === 'pick' || ev.altKey) { eyedrop(ev); return; }
  if (tool === 'fill') { fillAt(ev, ev.shiftKey); return; }
  if (tool === 'paste') { pasteNow(ev); return; }
  if (tool === 'base') { baseDown(ev); return; }
  if (tool === 'select') {
    const hit = hitAt(ev), w = hit && wallAt(hit), c = w && cellOn(w, ev);
    if (!c) { status('Start the rectangle on a wall (a side facing x or z), not a top.'); return; }
    selection = { ...w, s0: c.s, k0: c.k, s1: c.s, k1: c.k };
    selecting = true;
    renderer.domElement.setPointerCapture(ev.pointerId);
    drawSelection();
    return;
  }
  beginStroke();
  painting = true;
  renderer.domElement.setPointerCapture(ev.pointerId);
  paintAt(ev);
});
renderer.domElement.addEventListener('pointermove', (ev) => {
  if (painting && tool === 'base') baseAt(ev);
  else if (painting) paintAt(ev);
  if (selecting) {
    const c = cellOn(selection, ev);
    if (c && (c.s !== selection.s1 || c.k !== selection.k1)) {
      Object.assign(selection, { s1: c.s, k1: c.k });
      const { sMin, sMax, kMin, kMax } = selBox(selection);
      status(`Selecting ${sMax - sMin + 1}×${kMax - kMin + 1} tiles.`);
      drawSelection();
    }
  }
  if (tool === 'paste') pasteHover(ev);
  hover(ev);
  if (tool === 'base') baseHover(ev);
});
window.addEventListener('pointerup', () => {
  if (selecting) { selecting = false; copySelection(); }
  if (!painting) return;
  painting = false;
  baseStroke = null;
  endStroke();
});

async function init() {
  maps = await fetchOk('/api/maps', 'json');
  for (const m of maps) ui.map.add(new Option(m.name, m.name));
  const names = maps.map((m) => m.name);
  const asked = names.includes(location.hash.slice(1));
  const start = asked ? location.hash.slice(1) : 'bg003_01_c0_t00';
  ui.map.value = start;
  ui.map.onchange = () => goMap(ui.map.value);
  const step = (k) => { const i = names.indexOf(info ? info.name : start) + k; if (i >= 0 && i < names.length) goMap(names[i]); };
  $('mapsBtn').onclick = () => showMaps(true);
  $('mapsClose').onclick = () => showMaps(false);
  ui.mapFilter.oninput = ui.mapShow.onchange = ui.mapAll.onchange = drawMaps;
  const toggleDone = () => {
    if (!canSave()) { status(editsBroken); ui.done.checked = done; return; }
    done = ui.done.checked;
    setDirty(true);
  };
  ui.done.onchange = toggleDone;
  ui.holes.onchange = () => {
    if (!canSave()) { status(editsBroken); showHoles(); return; }
    holes = ui.holes.checked ? ui.holesNote.value.replace(/[#\r\n]/g, ' ').trim() : null;
    showHoles();
    setDirty(true);
    if (ui.holes.checked) ui.holesNote.focus();
  };
  ui.holesNote.oninput = () => {
    if (holes === null || !canSave()) return;
    holes = ui.holesNote.value.replace(/[#\r\n]/g, ' ').trim();
    setDirty(true);
  };
  ui.holesNote.onkeydown = (e) => {
    if (e.key === 'Enter' || e.key === 'Escape') { ui.holesNote.blur(); e.preventDefault(); }
    else if (e.ctrlKey && e.key.toLowerCase() === 's') { e.preventDefault(); save(); }
  };
  ui.save.onclick = save;
  for (const b of document.querySelectorAll('[data-tab]')) b.onclick = () => setTab(b.dataset.tab);
  window.addEventListener('beforeunload', (e) => { if (dirty) e.preventDefault(); });
  $('prev').onclick = () => step(-1);
  $('next').onclick = () => step(1);
  ui.mode.onchange = () => { if (!canPaint()) setTool('view'); preview(); };
  for (const el of [ui.hs, ui.tint, ui.cull, ui.painted]) el.onchange = applyToggles;
  ui.persp.onchange = () => setCamera(ui.persp.checked);
  ui.nearest.onchange = () => { if (material.uniforms.atlas.value) setFilter(material.uniforms.atlas.value); render(); };
  for (const b of document.querySelectorAll('[data-yaw]')) b.onclick = () => gameView(+b.dataset.yaw);
  for (const b of document.querySelectorAll('[data-tool]')) b.onclick = () => setTool(b.dataset.tool);
  const mirror = () => { if (tool === 'paste') mirrorClip(); else if (brush) { brush.ms ^= 1; setBrush(brush); } };
  const turn = () => { if (brush) { brush.turns = (brush.turns + 1) & 3; setBrush(brush); } };
  const atlas = () => setTab(ui.side.dataset.tab === 'atlas' ? 'tiles' : 'atlas');
  const block = () => {
    fullBlock = !fullBlock;
    setBrush(brush);
    status(blockNote() || (fullBlock ? 'Full block on: tiles get the top or bottom half of the block by their place on the wall.'
      : 'Full block off: tiles get the picked tile only.'));
  };
  $('mirror').onclick = mirror;
  ui.blockBtn.onclick = block;
  $('turn').onclick = turn;
  $('undo').onclick = undo;
  $('redo').onclick = redo;
  $('clipMirror').onclick = () => { if (tool !== 'paste') setTool('paste'); mirrorClip(); };
  for (const b of document.querySelectorAll('[data-zoom]')) b.onclick = () => { atlasZoom = +b.dataset.zoom; drawAtlas(); };
  const toggle = (el) => { el.checked = !el.checked; el.onchange(); };
  window.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' && !ui.mapsPane.hidden) { showMaps(false); return; }
    if (e.key === 'Escape' && tool === 'paste') { setTool('select'); return; }
    if (e.target.tagName === 'SELECT' || e.target.tagName === 'INPUT' && e.target.type === 'text' || e.metaKey || e.altKey) return;
    const k = e.key.toLowerCase();
    if (e.ctrlKey) {
      if (k === 's') save();
      else if (k === 'z' && !e.shiftKey) undo();
      else if (k === 'y' || (k === 'z' && e.shiftKey)) redo();
      else if (k === 'c' && selection) copySelection();
      else if (k === 'v') startPaste();
      else return;
      e.preventDefault();
      return;
    }
    const keys = {
      h: () => toggle(ui.hs), t: () => toggle(ui.tint), c: () => toggle(ui.cull), n: () => toggle(ui.nearest),
      p: () => toggle(ui.persp), g: () => toggle(ui.painted), q: () => quarterTurn(-1), e: () => quarterTurn(1),
      0: () => gameView(0), '[': () => step(-1), ']': () => step(1),
      v: () => setTool('view'), b: () => setTool('brush'), f: () => setTool('fill'), i: () => setTool('pick'),
      x: () => setTool('erase'), s: () => setTool('select'), u: () => setTool('base'), j: () => setTool('deepen'), m: mirror, r: turn, k: block, a: atlas, l: () => showMaps(ui.mapsPane.hidden),
      d: () => { if (!ui.done.disabled) toggle(ui.done); },
      o: () => { e.preventDefault(); if (!ui.holes.disabled) toggle(ui.holes); }, // the o isn't typed into the note it focuses
    };
    if (keys[k]) keys[k]();
  });
  window.addEventListener('resize', resize);
  setTool('view');
  setTab('tiles');
  setDirty(false);
  resize();
  await load(start);
  if (!asked) showMaps(true);
}

init();
// for scripted captures (a headless browser drives the page through this)
window.editor = {
  load, goMap, gameView, quarterTurn, ui, applyToggles, render, setTool, setBrush, undo, redo, preview, save, showMaps, setTab,
  get tiles() { return tileList; },
  get camera() { return camera; }, controls, get edits() { return edits; }, get brush() { return brush; },
  get fullBlock() { return fullBlock; }, toggleBlock: () => ui.blockBtn.click(),
  get maps() { return maps; }, get editsFile() { return editsFile; }, get done() { return done; }, get holes() { return holes; },
  get clip() { return clip; }, get selection() { return selection; }, get pasteAt() { return pasteAt; },
  get newTiles() { return newTiles; }, get shows() { return shows; },
  get cuts() { return cuts; }, get base() { return base; }, // ticket 48
  get view() { // ticket 34: which copies a frame draws
    const v = (m) => (m ? m.visible : null);
    return { turned: turnedView(), map: v(mapMesh), mapTurned: v(mapTurned), newAll: v(newMesh), new0: v(newMesh0) };
  },
};
