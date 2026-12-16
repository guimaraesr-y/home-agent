import { renderHistory, exportHistory } from "./history-ui.js";
import { bootReason } from "./boot-ui.js";
import {
  renderInventory,
  parseRouterImport,
  updateInventoryFreshness,
} from "./inventory-ui.js";
const $ = (id) => document.getElementById(id);
let inventoryData = null,
  inventoryTime = 0,
  inventoryRequest = 0,
  inventoryClock = 0,
  dashboardConnected = false;
function inventoryNow() {
  return (
    inventoryData.server_time + Math.max(0, performance.now() - inventoryClock)
  );
}
function ageInventory() {
  if (inventoryData)
    updateInventoryFreshness(
      $("inventory-results"),
      inventoryData,
      inventoryNow(),
      dashboardConnected,
    );
}
function showInventory() {
  if (!inventoryData) return;
  renderInventory(
    $("inventory-results"),
    inventoryData,
    $("inventory-search").value,
    async (item) => {
      if (!authenticated || demo) return;
      const alias = window.prompt("Nome do dispositivo", item.alias || "");
      if (alias === null) return;
      try {
        await api("/api/inventory/alias", {
          network: inventoryData.scope.network,
          ip: item.ip,
          mac: item.mac,
          alias,
        });
        await loadInventory(true);
      } catch (e) {
        set("inventory-message", e.message);
      }
    },
    inventoryNow(),
    dashboardConnected,
  );
}
async function loadInventory(force = false) {
  if (
    !authenticated ||
    demo ||
    (!force && inventoryTime && Date.now() - inventoryTime < 120000)
  )
    return;
  const current = ++inventoryRequest;
  try {
    const data = await api("/api/inventory");
    if (current !== inventoryRequest || !authenticated || demo) return;
    inventoryData = data;
    inventoryTime = Date.now();
    inventoryClock = performance.now();
    showInventory();
  } catch (e) {
    if (current !== inventoryRequest) return;
    inventoryData = null;
    set("inventory-results", "Inventário indisponível.");
    if (e.status === 401) resetView();
  }
}

let demo = false,
  historyData = null,
  historyTime = 0,
  historyRequest = 0,
  authenticated = false,
  sending = false,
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
  const cmds = data.commands || [];
  const busy = cmds.some((c) => ["queued", "dispatched"].includes(c.status));
  if (
    !sending &&
    cmds.length &&
    !busy &&
    $("command-message").textContent.includes("Aguarde")
  )
    set("command-message", "Resultado registrado no histórico de comandos.");
  const enabled = fresh && !!t?.control && !demo && !busy && !sending;
  $("wake").disabled = !enabled;
  $("enable-auto").disabled = !enabled || t?.mode === "auto";
  $("disable-auto").disabled = !enabled || t?.mode === "manual";
  set(
    "control-status",
    demo
      ? "DEMO"
      : !fresh
        ? "SEM SINAL"
        : !t?.control
          ? "ATUALIZE O ESP"
          : busy
            ? "COMANDO PENDENTE"
            : "DISPONÍVEL",
  );
  $("commands").replaceChildren();
  const actionName = {
    wake: "Ligar PC",
    auto: "Habilitar automático",
    manual: "Desabilitar automático",
  };
  const resultName = {
    queued: "Na fila",
    dispatched: "Enviado ao ESP",
    confirmed: "Confirmado pelo ESP",
    failed: "Falhou",
    expired: "Expirou sem envio",
    uncertain: "Resultado incerto",
  };
  const details = {
    packet_sent: "Pacote enviado; boot não confirmado",
    mode_persisted: "Modo salvo no ESP",
    already_reachable: "PC já alcançável",
    rate_limited: "Limite de tentativas",
    persistence_failed: "Falha ao salvar",
    invalid_monitor: "Alvo inválido",
    send_failed: "Falha de envio",
    busy: "ESP ocupado",
  };
  for (const c of cmds)
    row(
      $("commands"),
      actionName[c.action] || c.action,
      details[c.result] || date(c.created_at),
      resultName[c.status] || c.status,
    );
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
    "boot-reason",
    fresh && t?.boot_id
      ? bootReason(t.reset_reason)
      : "Causa do boot desconhecida",
  );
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
async function api(path, body) {
  const response = await fetch(path, {
    method: body === undefined ? "GET" : "POST",
    headers: body === undefined ? {} : { "Content-Type": "application/json" },
    body: body === undefined ? undefined : JSON.stringify(body),
    credentials: "same-origin",
    cache: "no-store",
    signal: AbortSignal.timeout(8000),
  });
  if (response.status === 401) {
    const e = new Error("Sessão inválida ou expirada");
    e.status = 401;
    throw e;
  }
  if (!response.ok) {
    const e = new Error("Solicitação recusada (" + response.status + ")");
    e.status = response.status;
    throw e;
  }
  return response.status === 204 ? null : response.json();
}
function resetView() {
  generation++;
  historyRequest++;
  inventoryRequest++;
  inventoryData = null;
  inventoryTime = 0;
  $("inventory-results").replaceChildren();
  $("inventory-search").value = "";
  $("router-json").value = "";
  set("inventory-message", "");
  clearInterval(timer);
  authenticated = false;
  demo = false;
  historyData = null;
  historyTime = 0;
  $("dashboard").hidden = true;
  $("logout").hidden = true;
  $("login").hidden = false;
  $("history-charts").replaceChildren();
  $("history-export").disabled = true;
  $("commands").replaceChildren();
  $("events").replaceChildren();
  $("targets").replaceChildren();
  set("command-message", "");
  set("power-message", "");
}
async function loadHistory(force = false) {
  if (!authenticated || demo) return;
  if (
    !force &&
    historyTime &&
    ($("history-days").value !== "1" || Date.now() - historyTime < 300000)
  )
    return;
  const current = ++historyRequest;
  const days = $("history-days").value;
  try {
    const data = await api("/api/history?days=" + days);
    if (current !== historyRequest || !authenticated) return;
    historyData = data;
    historyTime = Date.now();
    renderHistory(data, $("history-charts"), async (id) => {
      if (!window.confirm("Remover esta anotacao de queda de energia?")) return;
      try {
        await api("/api/power-events/remove", { id });
        void loadHistory(true);
      } catch (e) {
        set("power-message", e.message);
      }
    });
    $("history-export").disabled = false;
  } catch (e) {
    if (current !== historyRequest) return;
    if (e.status === 401) {
      resetView();
      set("login-error", e.message);
      return;
    }
    historyData = null;
    $("history-export").disabled = true;
    set("history-charts", "Histórico indisponível.");
  }
}
async function refresh() {
  const current = ++generation;
  if (demo) {
    render(sample());
    return;
  }
  try {
    const data = await api("/api/dashboard");
    if (current !== generation) return;
    authenticated = true;
    dashboardConnected = !!data.connected;
    ageInventory();
    render(data);
    $("login").hidden = true;
    $("dashboard").hidden = false;
    $("logout").hidden = false;
    void loadHistory();
    void loadInventory();
  } catch (e) {
    if (current !== generation) return;
    if (e.status === 401) {
      resetView();
      return;
    }
    dashboardConnected = false;
    ageInventory();
    if (!authenticated) {
      set("login-error", e.message);
      return;
    }
    render({
      server_time: Date.now(),
      connected: false,
      last_seen: null,
      telemetry: null,
      events: [],
      commands: [],
    });
    set("banner", "Falha de comunicação: " + e.message);
  }
}
function start() {
  clearInterval(timer);
  void refresh();
  timer = setInterval(refresh, 15000);
}
$("auth").addEventListener("submit", async (event) => {
  event.preventDefault();
  generation++;
  const secret = $("token").value;
  $("token").value = "";
  set("login-error", "");
  const button = $("auth").querySelector("button");
  button.disabled = true;
  try {
    await api("/api/session", { token: secret });
    demo = false;
    authenticated = true;
    start();
  } catch (e) {
    set("login-error", e.message);
  } finally {
    button.disabled = false;
  }
});
$("demo").addEventListener("click", () => {
  demo = true;
  inventoryRequest++;
  inventoryData = null;
  inventoryTime = 0;
  set("inventory-results", "Inventário real disponível após login.");
  authenticated = false;
  historyRequest++;
  historyData = null;
  $("history-export").disabled = true;
  set("history-charts", "Histórico real disponível após login.");
  $("login").hidden = true;
  $("dashboard").hidden = false;
  $("logout").hidden = false;
  start();
});
$("refresh").addEventListener("click", () => {
  void refresh();
  void loadHistory(true);
  void loadInventory(true);
});
$("logout").addEventListener("click", async () => {
  if (!demo) {
    try {
      await api("/api/logout", {});
    } catch (e) {
      set("banner", "Não foi possível encerrar a sessão. Tente novamente.");
      $("banner").hidden = false;
      return;
    }
  }
  resetView();
  set("login-error", "");
});
async function command(action) {
  if (!authenticated || demo || sending) return;
  if (
    action === "auto" &&
    !window.confirm(
      "Habilitar a recuperação automática? O ESP poderá religar o computador quando ele ficar indisponível.",
    )
  )
    return;
  sending = true;
  for (const id of ["wake", "enable-auto", "disable-auto"])
    $(id).disabled = true;
  set("command-message", "Enviando solicitação...");
  try {
    await api("/api/commands", { action });
    set(
      "command-message",
      "Solicitação registrada. Aguarde a confirmação do ESP.",
    );
  } catch (e) {
    set("command-message", e.message);
  } finally {
    sending = false;
    void refresh();
  }
}
$("wake").addEventListener("click", () => command("wake"));
$("enable-auto").addEventListener("click", () => command("auto"));
$("disable-auto").addEventListener("click", () => command("manual"));
$("history-days").addEventListener("change", () => {
  historyData = null;
  $("history-export").disabled = true;
  void loadHistory(true);
});
$("history-export").addEventListener("click", () => {
  if (historyData) exportHistory(historyData);
});
$("power-form").addEventListener("submit", async (event) => {
  event.preventDefault();
  if (!authenticated || demo) return;
  const start_ms = new Date($("power-start").value).getTime(),
    end_ms = new Date($("power-end").value).getTime();
  try {
    await api("/api/power-events", { start_ms, end_ms });
    set("power-message", "Queda anotada.");
    event.target.reset();
    void loadHistory(true);
  } catch (e) {
    set("power-message", e.message);
  }
});
$("inventory-refresh").addEventListener(
  "click",
  () => void loadInventory(true),
);
$("inventory-search").addEventListener("input", showInventory);
$("router-import").addEventListener("submit", async (event) => {
  event.preventDefault();
  if (!authenticated || demo) return;
  try {
    const body = parseRouterImport($("router-json").value);
    await api("/api/inventory/router", body);
    event.target.reset();
    set("inventory-message", "Registros importados.");
    await loadInventory(true);
  } catch (e) {
    set("inventory-message", e.message);
  }
});
setInterval(ageInventory, 1000);
window.addEventListener("offline", () => {
  dashboardConnected = false;
  ageInventory();
});
if ("serviceWorker" in navigator)
  navigator.serviceWorker.register("/sw.js").catch(() => {});
start();
