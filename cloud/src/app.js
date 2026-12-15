const $ = (id) => document.getElementById(id);
let token = "",
  demo = false,
  timer,
  generation = 0;
const status = (v) =>
  ({
    reachable: "Disponível",
    unreachable: "Sem resposta",
    unknown: "Desconhecido",
    invalid_target: "Alvo inválido",
    identity_mismatch: "Identidade incorreta",
    identity_unknown: "Identidade incerta",
  })[v] || "Desconhecido";
const date = (v) => (v ? new Date(v).toLocaleString("pt-BR") : "Nunca");
const set = (id, v, state = "") => {
  $(id).textContent = v;
  $(id).dataset.state = state;
};
function row(parent, name, detail, tag) {
  const e = document.createElement("div");
  e.className = "entry";
  const left = document.createElement("div"),
    title = document.createElement("strong"),
    small = document.createElement("small"),
    right = document.createElement("span");
  title.textContent = name;
  small.textContent = detail;
  right.textContent = tag;
  right.className = "tag";
  left.append(title, small);
  e.append(left, right);
  parent.append(e);
}
function render(data) {
  const t = data.telemetry,
    fresh = data.connected;
  set("updated", "Última comunicação: " + date(data.last_seen));
  $("banner").hidden = fresh && !demo;
  set(
    "banner",
    demo
      ? "Demonstração — dados ilustrativos, sem acesso ao seu ESP."
      : "Sem comunicação recente. Estados antigos não representam o estado atual.",
  );
  set("agent", fresh ? "Online" : "Sem sinal", fresh ? "good" : "bad");
  set("version", t ? "ESP8266 · v" + t.version : "ESP8266");
  set(
    "pc",
    fresh ? status(t?.pc_observation) : "Desconhecido",
    fresh && t?.pc_observation === "reachable" ? "good" : "",
  );
  set(
    "gateway",
    fresh ? status(t?.gateway) : "Desconhecido",
    fresh && t?.gateway === "reachable" ? "good" : "",
  );
  set(
    "mode",
    fresh
      ? t?.mode === "auto"
        ? "Recuperação automática"
        : "Modo manual"
      : "Estado não confirmado",
  );
  set("heap", fresh && t ? (t.free_heap / 1024).toFixed(1) + " KiB" : "—");
  set("signal", fresh && t ? t.rssi + " dBm" : "—");
  $("targets").replaceChildren();
  $("events").replaceChildren();
  for (const item of t?.targets ?? []) {
    const age = item.age_ms + Math.max(0, data.server_time - data.last_seen);
    row(
      $("targets"),
      item.id,
      age < 180000
        ? "Verificado há " + Math.floor(age / 1000) + " s"
        : "Verificação antiga",
      fresh && age < 180000 ? status(item.state) : "Desconhecido",
    );
  }
  if (!t?.targets?.length)
    row(
      $("targets"),
      "Nenhum alvo adicional",
      "Configure os alvos no firmware.",
      "—",
    );
  for (const event of data.events)
    row(
      $("events"),
      "PC: " + status(event.telemetry.pc_observation),
      "Gateway: " +
        status(event.telemetry.gateway) +
        " · " +
        event.telemetry.mode +
        (event.telemetry.targets.length
          ? " · " +
            event.telemetry.targets
              .map((t) => t.id + ": " + status(t.state))
              .join(" · ")
          : ""),
      date(event.observed_at),
    );
  if (!data.events.length)
    row($("events"), "Sem eventos", "As mudanças aparecerão aqui.", "—");
}
function sample() {
  const now = Date.now();
  const t = {
    version: "0.3.0",
    uptime_ms: 3600000,
    rssi: -51,
    free_heap: 36608,
    mode: "auto",
    pc_observation: "reachable",
    gateway: "reachable",
    targets: [
      { id: "servidor-local", state: "reachable", age_ms: 15000 },
      { id: "impressora", state: "unreachable", age_ms: 30000 },
    ],
  };
  return {
    server_time: now,
    connected: true,
    last_seen: now,
    telemetry: t,
    events: [
      { observed_at: now - 90000, telemetry: t },
      {
        observed_at: now - 3600000,
        telemetry: { ...t, pc_observation: "unreachable" },
      },
    ],
  };
}
async function refresh() {
  const current = ++generation;
  if (demo) {
    render(sample());
    return;
  }
  try {
    const response = await fetch("/api/dashboard", {
      headers: { Authorization: "Bearer " + token },
      cache: "no-store",
      signal: AbortSignal.timeout(8000),
    });
    if (!response.ok)
      throw new Error(
        response.status === 401 ? "Token inválido" : "Serviço indisponível",
      );
    const data = await response.json();
    if (current !== generation) return;
    render(data);
    $("login").hidden = true;
    $("dashboard").hidden = false;
    $("logout").hidden = false;
  } catch (error) {
    if (current !== generation) return;
    if ($("dashboard").hidden) {
      set("login-error", error.message);
      clearInterval(timer);
      token = "";
      return;
    }
    render({
      server_time: Date.now(),
      connected: false,
      last_seen: null,
      telemetry: null,
      events: [],
    });
    set("banner", "Falha de comunicação: " + error.message);
  }
}
function start() {
  clearInterval(timer);
  refresh();
  timer = setInterval(refresh, 30000);
}
$("auth").addEventListener("submit", (event) => {
  event.preventDefault();
  token = $("token").value;
  $("token").value = "";
  demo = false;
  start();
});
$("demo").addEventListener("click", () => {
  demo = true;
  token = "";
  $("login").hidden = true;
  $("dashboard").hidden = false;
  $("logout").hidden = false;
  start();
});
$("refresh").addEventListener("click", refresh);
$("logout").addEventListener("click", () => {
  generation++;
  clearInterval(timer);
  token = "";
  demo = false;
  $("dashboard").hidden = true;
  $("logout").hidden = true;
  $("login").hidden = false;
  set("login-error", "");
});
if ("serviceWorker" in navigator)
  navigator.serviceWorker.register("/sw.js").catch(() => {});
