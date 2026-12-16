const names = {
  power_on: "Inicialização por alimentação (SDK)",
  hardware_watchdog: "Watchdog de hardware",
  exception: "Exceção de firmware",
  software_watchdog: "Watchdog de software",
  software_restart: "Reinício de software / OTA possível",
  deep_sleep: "Retorno de deep sleep",
  external_reset: "Reset externo",
  unknown: "Causa desconhecida",
};
export function bootReason(value) {
  return names[value] || names.unknown;
}
export function renderBoots(parent, events) {
  const h = document.createElement("h3");
  h.textContent = "Inicializações do ESP";
  parent.append(h);
  if (!events.length) {
    const p = document.createElement("p");
    p.className = "muted";
    p.textContent = "Nenhuma inicialização registrada neste período.";
    parent.append(p);
  }
  for (const event of events) {
    const p = document.createElement("p");
    p.className = "power-entry";
    const when = new Date(event.observed_at).toLocaleString("pt-BR");
    p.textContent =
      when +
      " | " +
      bootReason(event.reason) +
      (event.previous_boot_id && event.previous_boot_id !== event.boot_id
        ? " | Novo boot observado"
        : " | Primeira observação deste boot");
    if (event.reason === "power_on")
      p.textContent +=
        ". Indício de retorno de alimentação do ESP, não prova falta de energia da residência.";
    parent.append(p);
  }
}
