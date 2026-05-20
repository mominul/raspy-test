let polling = null;
let connected = false;

function $(sel) { return document.querySelector(sel); }
function $$(sel) { return document.querySelectorAll(sel); }

function showToast(msg, isError) {
  const t = $("#toast");
  t.textContent = msg;
  t.className = "toast " + (isError ? "error" : "success") + " show";
  setTimeout(() => t.classList.remove("show"), 3000);
}

async function api(method, path, body) {
  try {
    const opts = { method, headers: { "Content-Type": "application/json" } };
    if (body !== undefined) opts.body = JSON.stringify(body);
    const resp = await fetch(path, opts);
    const data = await resp.json();
    if (!data.ok) {
      showToast(data.error || "Error", true);
      return null;
    }
    return data.data;
  } catch (e) {
    showToast("Connection lost", true);
    return null;
  }
}

function fmtTime(sec) {
  const h = Math.floor(sec / 3600) % 100;
  const m = Math.floor(sec / 60) % 60;
  const s = sec % 60;
  return [h, m, s].map(v => String(v).padStart(2, "0")).join(":");
}

function updateUI(state) {
  connected = true;
  $("#conn-dot").className = "dot online";
  $("#conn-text").textContent = "Connected";

  state.g.forEach((g, i) => {
    const card = $(`#gp${i}`);
    if (!card) return;
    card.querySelector(".mark-val").textContent = g.mk;
    card.querySelector(".timer-val").textContent = fmtTime(g.t);
    card.querySelector(".mark-status").textContent = g.mr ? "Running" : "Stopped";
    card.querySelector(".mark-status").className = "mark-status " + (g.mr ? "running" : "stopped");
    card.querySelector(".timer-status").textContent = g.tr ? "Running" : "Stopped";
    card.querySelector(".timer-status").className = "timer-status " + (g.tr ? "running" : "stopped");
    card.querySelector(".mark-interval-input").value = g.mi;
  });

  $("#title-input").placeholder = state.title || "Title";
  $("#bright-slider").value = state.bright;
  $("#bright-val").textContent = state.bright;
}

async function pollState() {
  const state = await api("GET", "/api/state");
  if (state) {
    updateUI(state);
  } else {
    connected = false;
    $("#conn-dot").className = "dot offline";
    $("#conn-text").textContent = "Disconnected";
  }
}

// Timer actions
function timerAction(action, group, extra) {
  const body = { group: String(group), ...extra };
  api("POST", `/api/timer/${action}`, body);
}

// Mark actions
function markAction(action, group, extra) {
  const body = { group: String(group), ...extra };
  api("POST", `/api/mark/${action}`, body);
}

// Event binding
document.addEventListener("DOMContentLoaded", () => {
  // Per-group controls
  for (let i = 0; i < 3; i++) {
    const card = $(`#gp${i}`);

    card.querySelector(".btn-timer-start").onclick = () => timerAction("start", i);
    card.querySelector(".btn-timer-stop").onclick = () => timerAction("stop", i);
    card.querySelector(".btn-timer-reset").onclick = () => timerAction("reset", i);

    card.querySelector(".btn-mark-start").onclick = () => markAction("start", i);
    card.querySelector(".btn-mark-stop").onclick = () => markAction("stop", i);
    card.querySelector(".btn-mark-reset").onclick = () => {
      const val = parseInt(card.querySelector(".mark-set-input").value) || 10;
      markAction("reset", i, { value: val });
    };

    card.querySelector(".btn-mark-plus").onclick = () => {
      const cur = parseInt(card.querySelector(".mark-val").textContent) || 0;
      markAction("set", i, { value: Math.min(cur + 1, 99) });
    };
    card.querySelector(".btn-mark-minus").onclick = () => {
      const cur = parseInt(card.querySelector(".mark-val").textContent) || 0;
      markAction("set", i, { value: Math.max(cur - 1, 0) });
    };

    card.querySelector(".btn-mark-interval").onclick = () => {
      const ms = parseInt(card.querySelector(".mark-interval-input").value) || 3000;
      markAction("interval", i, { ms });
    };
  }

  // Title
  $("#btn-title").onclick = () => {
    const text = $("#title-input").value.trim();
    if (text) api("POST", "/api/title", { text });
  };

  // Brightness
  $("#bright-slider").oninput = (e) => {
    $("#bright-val").textContent = e.target.value;
  };
  $("#bright-slider").onchange = (e) => {
    api("POST", "/api/brightness", { value: parseInt(e.target.value) });
  };

  // Global controls
  $("#btn-start-all").onclick = () => timerAction("start", "*");
  $("#btn-stop-all").onclick = () => timerAction("stop", "*");
  $("#btn-reset-all").onclick = () => timerAction("reset", "*");
  $("#btn-clear").onclick = () => api("POST", "/api/clear");

  // Start polling
  pollState();
  polling = setInterval(pollState, 1000);
});
