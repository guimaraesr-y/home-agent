const ip = (v) =>
  [v >>> 24, (v >>> 16) & 255, (v >>> 8) & 255, v & 255].join(".");
const mac = (v) => v.match(/../g).join(":").toUpperCase();
const date = (v) =>
  v ? new Date(v).toLocaleString("pt-BR") : "Não registrada";
const roles = {
  agent: "Home Agent",
  gateway: "Endereço do gateway",
  pc_address: "Endereço configurado do PC",
  other: "Dispositivo",
};
const el = (tag, value, cls) => {
  const n = document.createElement(tag);
  n.textContent = value;
  if (cls) n.className = cls;
  return n;
};
export function renderInventory(
  root,
  data,
  query,
  onRename,
  now = data.server_time,
  connected = true,
) {
  root.replaceChildren();
  const scope = data.scope;
  const fresh = connected && scope && now - scope.observed_at < 90000;
  const summary = scope?.supported
    ? ip(scope.network) +
      "/" +
      (32 - Math.log2((~scope.mask >>> 0) + 1)) +
      " · " +
      data.devices.length +
      " registros LAN · " +
      (fresh ? "Agente comunicando" : "Coleta desatualizada")
    : "Coleta LAN ainda indisponível ou rede fora do limite suportado.";
  const summaryNode = el("p", summary, "muted");
  summaryNode.dataset.inventorySummary = "true";
  root.append(summaryNode);
  let matched = 0;
  const needle = query.trim().toLowerCase();
  const match = (...values) => values.join(" ").toLowerCase().includes(needle);
  for (const v of data.devices) {
    const address = ip(v.ip),
      hardware = mac(v.mac);
    if (!match(address, hardware, v.alias, roles[v.role])) continue;
    matched++;
    const item = el("article", "", "inventory-device");
    const title = el("div", "", "inventory-title");
    title.append(
      el("strong", v.alias || roles[v.role] || "Dispositivo"),
      el(
        "span",
        v.evidence === 2
          ? "ESP registrado"
          : fresh && v.last_response && now - v.last_response < 90000
            ? "Resposta recente"
            : v.evidence === 1
              ? "Resposta ICMP registrada"
              : "Registro ARP",
        "tag",
      ),
    );
    const tag = title.lastElementChild;
    tag.dataset.inventoryEvidence = String(v.evidence);
    tag.dataset.inventoryResponse = String(v.last_response || 0);
    const details = el("div", "", "inventory-details");
    for (const [k, val] of [
      ["IP", address],
      ["MAC", hardware],
      [
        "Tipo de MAC",
        parseInt(v.mac.slice(0, 2), 16) & 2
          ? "Local / possivelmente aleatório"
          : "Universal",
      ],
      ["Prefixo", hardware.slice(0, 8)],
      ["Primeira observação", date(v.first_seen)],
      ["Última observação", date(v.last_seen)],
      ["Última resposta", date(v.last_response)],
    ]) {
      const cell = el("div", "", "");
      cell.append(el("small", k), el("span", val));
      details.append(cell);
    }
    const button = el("button", "Renomear");
    button.type = "button";
    button.addEventListener("click", () => onRename(v));
    item.append(title, details, button);
    root.append(item);
  }
  let routerHeading = false;
  if (data.router_devices.length) {
    for (const v of data.router_devices) {
      if (
        !match(ip(v.ip), mac(v.mac), v.name, v.vendor, v.connection, v.segment)
      )
        continue;
      if (!routerHeading) {
        root.append(el("h3", "Registros importados do roteador"));
        routerHeading = true;
      }
      matched++;
      const item = el("article", "", "inventory-device");
      item.append(
        el("strong", v.name || "Dispositivo do roteador"),
        el("p", ip(v.ip) + " · " + mac(v.mac)),
        el(
          "p",
          [v.vendor, v.connection, v.segment].filter(Boolean).join(" · ") ||
            "Sem metadados adicionais",
        ),
        el(
          "small",
          "Importado em " +
            date(v.observed_at) +
            " · Não confirma presença atual",
        ),
      );
      root.append(item);
    }
  }
  if (data.truncated)
    root.append(el("p", "Limite de registros exibidos atingido.", "muted"));
  if (matched === 0)
    root.append(el("p", "Nenhum dispositivo correspondente.", "muted"));
}
export function parseRouterImport(raw) {
  const records = JSON.parse(raw);
  if (!Array.isArray(records) || !records.length || records.length > 30)
    throw new Error("Informe um array JSON de 1 a 30 dispositivos.");
  return {
    devices: records.map((v) => {
      const parts = String(v.ip).split(".");
      if (
        parts.length !== 4 ||
        parts.some((p) => !/^\d{1,3}$/.test(p) || Number(p) > 255)
      )
        throw new Error("IP inválido");
      return {
        ip: parts.reduce((n, p) => n * 256 + Number(p), 0),
        mac: String(v.mac).replace(/[:-]/g, "").toLowerCase(),
        name: v.name ?? "",
        vendor: v.vendor ?? "",
        connection: v.connection ?? "",
        segment: v.segment ?? "",
      };
    }),
  };
}

export function updateInventoryFreshness(root, data, now, connected) {
  const fresh =
    connected && data.scope?.supported && now - data.scope.observed_at < 90000;
  const summary = root.querySelector("[data-inventory-summary]");
  if (summary && data.scope?.supported) {
    summary.textContent =
      ip(data.scope.network) +
      "/" +
      (32 - Math.log2((~data.scope.mask >>> 0) + 1)) +
      " | " +
      data.devices.length +
      " registros LAN | " +
      (fresh ? "Agente comunicando" : "Coleta desatualizada");
  }
  for (const tag of root.querySelectorAll("[data-inventory-evidence]")) {
    const evidence = Number(tag.dataset.inventoryEvidence),
      response = Number(tag.dataset.inventoryResponse);
    tag.textContent =
      evidence === 2
        ? "ESP registrado"
        : fresh && response && now - response < 90000
          ? "Resposta recente"
          : evidence === 1
            ? "Resposta ICMP registrada"
            : "Registro ARP";
  }
}
