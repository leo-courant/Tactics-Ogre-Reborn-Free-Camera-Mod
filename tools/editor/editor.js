// Hidden Sides editor, slice 1 (ticket 19): view a map with its Hidden Sides.
// The server (serve.py) hands over the map's vertex block, the generator's new
// vertices (same 36-byte layout) and the colour atlas.
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';

const STEP = 1 / Math.sqrt(6); // one height step, in world units
const STRIDE = 9; // floats per 36-byte vertex: pos 3, nrm 3, colour (BGRA bytes) 1, uv 2
// The Default View's forward vector (docs/camera-code.md, tools/hstest/render.c).
const F0 = new THREE.Vector3(-0.612, -0.5, -0.612).normalize();

const $ = (id) => document.getElementById(id);
const ui = {
  map: $('map'), mode: $('mode'), hs: $('hs'), tint: $('tint'), cull: $('cull'), nearest: $('nearest'), persp: $('persp'),
  stats: $('stats'), pick: $('pick'), mapname: $('mapname'),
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
      vec3 c = min(texture2D(atlas, vUv).rgb * vCol * (255.0 / 128.0), 1.0);
      gl_FragColor = vec4(mix(c, vec3(0.9, 0.15, 0.8), tint), 1.0);
    }`,
});
const newMaterial = material.clone();

let mapMesh = null, newMesh = null, info = null, side = THREE.FrontSide, maps = [];
const outline = new THREE.LineLoop(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ color: 0xffff00, depthTest: false }));
outline.renderOrder = 1;
outline.visible = false;
scene.add(outline);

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

async function fetchOk(url, how) {
  const r = await fetch(url);
  if (!r.ok) throw new Error(`${url}: ${r.status} ${await r.text()}`);
  return r[how]();
}

async function load(name, keepView) {
  ui.stats.textContent = `loading ${name} ...`;
  ui.pick.textContent = '';
  const mode = ui.mode.value;
  try {
    info = await fetchOk(`/api/map/${name}/info?mode=${mode}`, 'json');
    const [mesh, nv, tex] = await Promise.all([
      fetchOk(`/api/map/${name}/mesh.bin`, 'arrayBuffer'),
      fetchOk(`/api/map/${name}/new.bin?mode=${mode}`, 'arrayBuffer'),
      new THREE.TextureLoader().loadAsync(`/api/map/${name}/atlas.png`),
    ]);
    tex.flipY = false; // uv (0,0) is the atlas's first row
    tex.colorSpace = THREE.NoColorSpace;
    tex.generateMipmaps = false;
    setFilter(tex);
    for (const m of [mapMesh, newMesh]) if (m) { scene.remove(m); m.geometry.dispose(); }
    material.uniforms.atlas.value?.dispose();
    material.uniforms.atlas.value = newMaterial.uniforms.atlas.value = tex;
    side = winding(mesh);
    mapMesh = new THREE.Mesh(geometry(mesh), material);
    newMesh = new THREE.Mesh(geometry(nv), newMaterial);
    newMesh.userData.isNew = true;
    scene.add(mapMesh, newMesh);
    applyToggles();
    ui.mapname.textContent = `${info.mapname}  ${info.width}×${info.depth}`;
    ui.stats.textContent = `${info.vertices / 3} map triangles, ${nv.byteLength / 108} new\n${info.stats}`;
    if (location.hash.slice(1) !== name) history.replaceState(null, '', '#' + name);
    if (!keepView) gameView(0);
    render();
  } catch (e) {
    ui.stats.textContent = String(e);
  }
}

function setFilter(tex) {
  tex.minFilter = tex.magFilter = ui.nearest.checked ? THREE.NearestFilter : THREE.LinearFilter;
  tex.needsUpdate = true;
}

function applyToggles() {
  if (!mapMesh) return;
  material.side = newMaterial.side = ui.cull.checked ? side : THREE.DoubleSide;
  material.needsUpdate = newMaterial.needsUpdate = true;
  newMesh.visible = ui.hs.checked;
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

function render() {
  renderer.render(scene, camera);
}

let frame = 10; // half the height the ortho camera shows at zoom 1
function resize() {
  const a = window.innerWidth / window.innerHeight;
  renderer.setSize(window.innerWidth, window.innerHeight);
  persp.aspect = a;
  ortho.top = frame, ortho.bottom = -frame, ortho.left = -frame * a, ortho.right = frame * a;
  for (const c of [ortho, persp]) c.updateProjectionMatrix();
  render();
}

// What the mouse is over: the tile key slice 2's edits will use (facing, plane, cell, step).
const ray = new THREE.Raycaster(), mouse = new THREE.Vector2();
function facing(n) {
  if (n.y > 0.9) return 'up';
  if (n.y < -0.9) return 'down';
  const d = [['+x', n.x], ['-x', -n.x], ['+z', n.z], ['-z', -n.z]].find(([, v]) => v > 0.9);
  return d ? d[0] : 'other';
}
function pick(ev) {
  if (!mapMesh) return;
  mouse.set(ev.clientX / window.innerWidth * 2 - 1, -ev.clientY / window.innerHeight * 2 + 1);
  ray.setFromCamera(mouse, camera);
  const hit = ray.intersectObjects([mapMesh, newMesh].filter((m) => m.visible), false)[0];
  if (!hit) {
    ui.pick.textContent = '';
    if (outline.visible) { outline.visible = false; render(); }
    return;
  }
  const g = hit.object.geometry, pos = g.attributes.position, nrm = g.attributes.normal;
  const t = hit.faceIndex, n = new THREE.Vector3().fromBufferAttribute(nrm, 3 * t), p = hit.point;
  const d = facing(n);
  let where;
  if (d === '+x' || d === '-x') where = `plane x=${(Math.round(p.x * 8) / 8)}  cell z ${Math.floor(p.z)}  step ${Math.floor(p.y / STEP + 1e-4)}`;
  else if (d === '+z' || d === '-z') where = `plane z=${(Math.round(p.z * 8) / 8)}  cell x ${Math.floor(p.x)}  step ${Math.floor(p.y / STEP + 1e-4)}`;
  else where = `cell ${Math.floor(p.x)},${Math.floor(p.z)}  height ${(p.y / STEP).toFixed(2)} steps`;
  ui.pick.textContent = `${hit.object.userData.isNew ? 'new face' : 'map face'} ${t}, facing ${d}\n${where}\nuv ${hit.uv.x.toFixed(4)} ${hit.uv.y.toFixed(4)}  (texel ${Math.floor(hit.uv.x * 2048)}, ${Math.floor(hit.uv.y * 1024)})`;
  const pts = [0, 1, 2].map((i) => new THREE.Vector3().fromBufferAttribute(pos, 3 * t + i).addScaledVector(n, 0.005));
  outline.geometry.setFromPoints(pts);
  outline.visible = true;
  render();
}

async function init() {
  maps = await fetchOk('/api/maps', 'json');
  for (const m of maps) ui.map.add(new Option(m, m));
  const start = maps.includes(location.hash.slice(1)) ? location.hash.slice(1) : 'bg003_01_c0_t00';
  ui.map.value = start;
  ui.map.onchange = () => load(ui.map.value);
  const step = (k) => { const i = maps.indexOf(ui.map.value) + k; if (i >= 0 && i < maps.length) { ui.map.value = maps[i]; load(maps[i]); } };
  $('prev').onclick = () => step(-1);
  $('next').onclick = () => step(1);
  ui.mode.onchange = () => load(ui.map.value, true);
  for (const el of [ui.hs, ui.tint, ui.cull]) el.onchange = applyToggles;
  ui.persp.onchange = () => setCamera(ui.persp.checked);
  ui.nearest.onchange = () => { if (material.uniforms.atlas.value) setFilter(material.uniforms.atlas.value); render(); };
  for (const b of document.querySelectorAll('[data-yaw]')) b.onclick = () => gameView(+b.dataset.yaw);
  const toggle = (el) => { el.checked = !el.checked; el.onchange(); };
  window.addEventListener('keydown', (e) => {
    if (e.target.tagName === 'SELECT' || e.ctrlKey || e.metaKey || e.altKey) return;
    const k = e.key.toLowerCase();
    if (k === 'h') toggle(ui.hs);
    else if (k === 't') toggle(ui.tint);
    else if (k === 'c') toggle(ui.cull);
    else if (k === 'n') toggle(ui.nearest);
    else if (k === 'p') toggle(ui.persp);
    else if (k === 'q') quarterTurn(-1);
    else if (k === 'e') quarterTurn(1);
    else if (k === '0') gameView(0);
    else if (k === '[') step(-1);
    else if (k === ']') step(1);
  });
  renderer.domElement.addEventListener('pointermove', pick);
  window.addEventListener('resize', resize);
  resize();
  await load(start);
}

init();
// for scripted captures (a headless browser drives the page through this)
window.editor = { load, gameView, quarterTurn, ui, applyToggles, render, get camera() { return camera; }, controls };
