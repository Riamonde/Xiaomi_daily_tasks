const els = {
  stateBadge: document.getElementById("stateBadge"),
  statusText: document.getElementById("statusText"),
  startBtn: document.getElementById("startBtn"),
  manualBtn: document.getElementById("manualBtn"),
  debugWakeBtn: document.getElementById("debugWakeBtn"),
  stopBtn: document.getElementById("stopBtn"),
  audioPlayer: document.getElementById("audioPlayer"),
  pagePlayBtn: document.getElementById("pagePlayBtn"),
  speakerPlayBtn: document.getElementById("speakerPlayBtn"),
  recordMeta: document.getElementById("recordMeta"),
  transcriptText: document.getElementById("transcriptText"),
  logList: document.getElementById("logList"),
};

let lastState = "";
let lastUrl = "";

function log(message) {
  const line = document.createElement("div");
  line.textContent = `${new Date().toLocaleTimeString()}  ${message}`;
  els.logList.prepend(line);
}

function setBadge(state) {
  const labels = {
    idle: "待启动",
    listening: "监听中",
    keyword_detected: "已唤醒",
    recording: "录音中",
    recorded: "已录音",
    playing: "播放中",
    error: "异常",
  };
  els.stateBadge.className = `badge ${state || "idle"}`;
  els.stateBadge.textContent = labels[state] || state || "未知";
}

async function postJson(url) {
  const response = await fetch(url, { method: "POST" });
  const payload = await response.json();
  if (!response.ok || !payload.ok) {
    throw new Error(payload.error || payload.message || "请求失败");
  }
  return payload;
}

async function refreshState() {
  try {
    const response = await fetch("/api/state");
    const state = await response.json();
    if (!state.ok) {
      throw new Error(state.error || "状态读取失败");
    }
    renderState(state);
  } catch (error) {
    setBadge("error");
    els.statusText.textContent = error.message;
  }
}

function renderState(state) {
  setBadge(state.state);
  els.statusText.textContent = state.message || "";
  els.transcriptText.textContent = state.transcript ? `识别文本：${state.transcript}` : "识别文本：暂无";

  const listening = state.state === "listening" || state.state === "keyword_detected" || state.state === "recording";
  els.startBtn.disabled = listening;
  els.stopBtn.disabled = !state.listening;
  els.manualBtn.disabled = state.listening || state.state === "recording" || state.state === "keyword_detected";
  els.debugWakeBtn.disabled = !state.listening;

  if (state.last_recording_url && state.last_recording_url !== lastUrl) {
    lastUrl = state.last_recording_url;
    els.audioPlayer.src = state.last_recording_url;
    els.recordMeta.textContent = state.last_recording_file || "latest.wav";
    els.pagePlayBtn.disabled = false;
    els.speakerPlayBtn.disabled = false;
  }

  if (state.state !== lastState) {
    lastState = state.state;
    log(state.message || `状态：${state.state}`);
  }
}

async function startListening() {
  try {
    const state = await postJson("/api/listen/start");
    renderState(state);
  } catch (error) {
    log(error.message);
  }
}

async function stopListening() {
  try {
    const state = await postJson("/api/listen/stop");
    renderState(state);
  } catch (error) {
    log(error.message);
  }
}

async function manualRecord() {
  try {
    els.manualBtn.disabled = true;
    els.statusText.textContent = "正在使用 S3 tinycap 录音。";
    const result = await postJson("/api/record");
    lastUrl = result.url;
    els.audioPlayer.src = result.url;
    els.recordMeta.textContent = result.file;
    els.pagePlayBtn.disabled = false;
    els.speakerPlayBtn.disabled = false;
    log(`录音完成：${result.file}`);
    await refreshState();
  } catch (error) {
    log(error.message);
  } finally {
    els.manualBtn.disabled = false;
  }
}

async function debugWake() {
  try {
    await postJson("/api/debug/wake");
    log("已发送调试唤醒，下一轮 tinycap 片段结束后会触发录音。");
  } catch (error) {
    log(error.message);
  }
}

async function speakerPlay() {
  try {
    const result = await postJson("/api/play");
    log(`已调用扬声器播放：${result.command}`);
    await refreshState();
  } catch (error) {
    log(error.message);
  }
}

els.startBtn.addEventListener("click", startListening);
els.stopBtn.addEventListener("click", stopListening);
els.manualBtn.addEventListener("click", manualRecord);
els.debugWakeBtn.addEventListener("click", debugWake);
els.pagePlayBtn.addEventListener("click", () => {
  if (els.audioPlayer.src) {
    els.audioPlayer.play();
  }
});
els.speakerPlayBtn.addEventListener("click", speakerPlay);

refreshState();
setInterval(refreshState, 700);
