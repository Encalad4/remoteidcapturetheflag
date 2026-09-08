/* ============================================================================
 *  viewer.js - DRIP-Lite Remote ID Viewer (client)
 * ============================================================================
 *  Conecta num WebSocket do backend Python (scanner.py) e recebe snapshots
 *  do estado dos UAVs. Toda decodificacao e validacao HMAC e feita no
 *  servidor - aqui so renderizamos.
 * ============================================================================ */

const cardsEl  = document.getElementById("cards");
const emptyEl  = document.getElementById("empty");
const wsStatus = document.getElementById("ws-status");
const footer   = document.getElementById("footer-status");

let ws = null;
let reconnectDelay = 1000;

function connectWS() {
  const url = (location.protocol === "https:" ? "wss://" : "ws://") + location.host + "/ws";
  ws = new WebSocket(url);

  ws.onopen = () => {
    reconnectDelay = 1000;
    wsStatus.textContent = "connected";
    wsStatus.className = "status-badge ok";
    footer.textContent = "Receiving data from Python backend (bleak)";
    footer.classList.remove("err");
  };

  ws.onclose = () => {
    wsStatus.textContent = "disconnected";
    wsStatus.className = "status-badge err";
    footer.textContent = `Disconnected. Reconnecting in ${reconnectDelay/1000}s...`;
    footer.classList.add("err");
    setTimeout(connectWS, reconnectDelay);
    reconnectDelay = Math.min(reconnectDelay * 1.5, 10000);
  };

  ws.onerror = () => {
    wsStatus.textContent = "error";
    wsStatus.className = "status-badge err";
  };

  ws.onmessage = ev => {
    try {
      const snap = JSON.parse(ev.data);
      render(snap);
    } catch (e) {
      console.error("parse failed:", e);
    }
  };
}

// -------- Render ------------------------------------------------------------
function trustBadgeClass(t) {
  return ({
    TRUSTED:   "trusted",
    PLAIN_RID: "plainrid",
    FORGED:    "forged",
    REPLAYED:  "replayed",
  })[t] || "plainrid";
}

function trustLabel(t) {
  return ({
    TRUSTED:   "TRUSTED",
    PLAIN_RID: "PLAIN RID",
    FORGED:    "FORGED",
    REPLAYED:  "REPLAYED",
  })[t] || t;
}

function cardId(mac) { return "card-" + mac.replace(/:/g, ""); }

function render(snap) {
  const seen = new Set();

  if (!snap.uavs || snap.uavs.length === 0) {
    emptyEl.style.display = "block";
  } else {
    emptyEl.style.display = "none";
  }

  for (const u of (snap.uavs || [])) {
    seen.add(cardId(u.mac));
    renderCard(u);
  }

  // Remove cards de UAVs que nao apareceram no snapshot
  for (const el of cardsEl.querySelectorAll(".card")) {
    if (!seen.has(el.id)) el.remove();
  }
}

function renderCard(u) {
  const id = cardId(u.mac);
  let el = document.getElementById(id);
  if (!el) {
    el = document.createElement("div");
    el.id = id;
    el.className = "card";
    cardsEl.appendChild(el);
  }
  const klass = trustBadgeClass(u.trust);
  el.className = "card " + klass;

  const authHex = u.lastAuth ? u.lastAuth.macHex : "";

  el.innerHTML = `
    <div class="hdr">
      <div class="mac">${u.mac}</div>
      <span class="badge ${klass}">${trustLabel(u.trust)}</span>
    </div>
    <div class="field"><span class="k">UAS ID:</span><span class="v">${u.uasId || "—"}</span></div>
    <div class="field"><span class="k">Operator:</span><span class="v">${u.opId || "—"}</span></div>
    <div class="field"><span class="k">Position:</span><span class="v mono">${
      u.loc ? u.loc.lat.toFixed(5) + ", " + u.loc.lon.toFixed(5) : "—"
    }</span></div>
    <div class="field"><span class="k">Altitude:</span><span class="v mono">${
      u.loc ? u.loc.alt_geo.toFixed(1) + " m" : "—"
    }</span></div>
    <div class="sep"></div>
    <div class="pills">
      <span class="pill ${u.uasId    ? "on" : "off"}">BasicID</span>
      <span class="pill ${u.loc      ? "on" : "off"}">Location</span>
      <span class="pill ${u.opId     ? "on" : "off"}">OpID</span>
      <span class="pill ${u.lastAuth ? "on" : "off"}">Auth</span>
    </div>
    ${u.lastAuth ? `
      <div class="auth-line">
        <span style="color:var(--muted)">ts=</span><span class="hmac">${u.lastAuth.ts}</span>
        <span style="color:var(--muted);margin-left:8px">hmac[0..6]=</span><span class="hmac">${authHex.slice(0,12)}...</span>
      </div>` : ""}
    ${u.trustReason ? `<div class="auth-line" style="color:var(--muted);margin-top:4px">${u.trustReason}</div>` : ""}
    <div class="auth-line" style="color:var(--muted);margin-top:4px">RSSI ${u.rssi} · pkts ${u.nPackets} · loc ${u.nLoc} · auth ${u.nAuth}</div>
  `;
}

connectWS();
