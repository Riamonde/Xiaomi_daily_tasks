const $ = (id) => document.getElementById(id);

const fanOn = $('fanOn');
const fanSpeed = $('fanSpeed');
const fanSpeedText = $('fanSpeedText');
const lightOn = $('lightOn');
const lightColor = $('lightColor');
const brightness = $('brightness');
const brightnessText = $('brightnessText');
const lightPreview = $('lightPreview');
const curtainOpen = $('curtainOpen');
const curtainPosition = $('curtainPosition');
const curtainText = $('curtainText');
const curtainLeft = $('curtainLeft');
const curtainRight = $('curtainRight');
const statusText = $('statusText');
const modeBadge = $('modeBadge');

async function api(path, payload) {
  const res = await fetch(path, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(payload),
  });
  const data = await res.json();
  if (!data.ok) throw new Error(data.error || 'request failed');
  renderStatus(data.status);
  return data;
}

async function getStatus() {
  const res = await fetch('/api/status');
  renderStatus(await res.json());
}

function renderStatus(status) {
  modeBadge.textContent = status.simulate ? '模拟模式' : '硬件模式';
  modeBadge.style.color = status.simulate ? '#ffd166' : '#72f1b8';
  statusText.textContent = JSON.stringify(status, null, 2);
}

function updateFan(send = true) {
  fanSpeedText.textContent = fanSpeed.value;
  if (send) api('/api/fan', { on: fanOn.checked, speed: Number(fanSpeed.value) }).catch(alert);
}

function updateLight(send = true) {
  brightnessText.textContent = brightness.value;
  const c = lightColor.value;
  lightPreview.style.background = lightOn.checked
    ? `linear-gradient(135deg, ${c}, rgba(255,255,255,.25))`
    : '#1d2433';
  if (send) api('/api/light', { on: lightOn.checked, color: c, brightness: Number(brightness.value) }).catch(alert);
}

function updateCurtain(send = true) {
  const value = Number(curtainPosition.value);
  curtainText.textContent = value;
  const cover = 50 - value / 2;
  curtainLeft.style.width = `${cover}%`;
  curtainRight.style.width = `${cover}%`;
  if (send) api('/api/curtain', { open: curtainOpen.checked, position: value }).catch(alert);
}

fanOn.addEventListener('change', () => updateFan());
fanSpeed.addEventListener('input', () => updateFan(false));
fanSpeed.addEventListener('change', () => updateFan(true));

document.querySelectorAll('[data-fan]').forEach(btn => btn.addEventListener('click', () => {
  fanOn.checked = true;
  fanSpeed.value = btn.dataset.fan;
  updateFan();
}));

lightOn.addEventListener('change', () => updateLight());
lightColor.addEventListener('input', () => updateLight(false));
lightColor.addEventListener('change', () => updateLight(true));
brightness.addEventListener('input', () => updateLight(false));
brightness.addEventListener('change', () => updateLight(true));

document.querySelectorAll('[data-color]').forEach(btn => btn.addEventListener('click', () => {
  lightOn.checked = true;
  lightColor.value = btn.dataset.color;
  updateLight();
}));

curtainOpen.addEventListener('change', () => {
  if (curtainOpen.checked && Number(curtainPosition.value) === 0) curtainPosition.value = 100;
  if (!curtainOpen.checked) curtainPosition.value = 0;
  updateCurtain();
});
curtainPosition.addEventListener('input', () => {
  curtainOpen.checked = Number(curtainPosition.value) > 0;
  updateCurtain(false);
});
curtainPosition.addEventListener('change', () => updateCurtain(true));

document.querySelectorAll('[data-curtain]').forEach(btn => btn.addEventListener('click', () => {
  const v = Number(btn.dataset.curtain);
  curtainPosition.value = v;
  curtainOpen.checked = v > 0;
  updateCurtain();
}));

updateFan(false);
updateLight(false);
updateCurtain(false);
getStatus();
setInterval(getStatus, 3000);
