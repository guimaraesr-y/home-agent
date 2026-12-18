import { renderBoots } from "./boot-ui.js";
const minute = 60000;
const label = (ms) =>
  new Date(ms).toLocaleString("pt-BR", {
    day: "2-digit",
    month: "2-digit",
    hour: "2-digit",
    minute: "2-digit",
  });
const duration = (n) => {
  const whole = Math.round(n);
  const hours = Math.floor(whole / 60),
    mins = whole % 60;
  return hours ? hours + " h " + mins + " min" : whole + " min";
};
const rows = [
  {
    label: "Internet / conectividade externa",
    up: "internet_up",
    down: "internet_down",
    good: "Comunicação confirmada",
    bad: "Sondas externas sem resposta",
  },
  {
    label: "Computador",
    up: "pc_up",
    down: "pc_down",
    good: "Alcançável",
    bad: "Sem resposta",
  },
  {
    label: "Gateway",
    up: "gateway_up",
    down: "gateway_down",
    good: "Alcançável",
    bad: "Sem resposta",
  },
];
// Resumo percentual apenas sobre amostras observadas; lacunas sem evidência
// ficam fora do denominador para não virarem disponibilidade inventada.
// O estado é semântico: 0% nunca pode parecer sucesso, parcial é neutro e
// só 100% observado usa a cor de sucesso. Sem amostras, não há resumo.
export function historySummary(reachable, observed, goodLabel) {
  if (!observed) return null;
  const percent = (reachable / observed) * 100;
  // Parcial nunca arredonda para os extremos exatos: 100,0% e 0,0% são
  // reservados a todas/nenhuma amostra alcançável.
  const shown =
    reachable > 0 && reachable < observed && percent > 99.95
      ? ">99,9%"
      : reachable > 0 && reachable < observed && percent < 0.05
        ? "<0,1%"
        : percent.toFixed(1).replace(".", ",") + "%";
  return {
    percent: shown,
    text: " “" + goodLabel.toLowerCase() + "” nas amostras observadas",
    state:
      reachable === 0 ? "bad" : reachable === observed ? "good" : "partial",
  };
}
function chart(parent, name, buckets, values, legends, summary = null) {
  const section = document.createElement("section");
  section.className = "chart-row";
  const head = document.createElement("div");
  head.className = "chart-head";
  const title = document.createElement("h3");
  title.textContent = name;
  head.append(title);
  if (summary) {
    const note = document.createElement("span");
    note.className = "chart-summary";
    const strong = document.createElement("strong");
    strong.textContent = summary.percent;
    strong.dataset.state = summary.state;
    note.append(strong, document.createTextNode(summary.text));
    head.append(note);
  }
  const track = document.createElement("div");
  track.className = "chart-track";
  const total = values.reduce(
    (acc, v) => acc.map((x, i) => x + v[i]),
    [0, 0, 0],
  );
  for (let i = 0; i < buckets.length; i++) {
    const b = buckets[i],
      v = values[i],
      sum = v.reduce((a, x) => a + x, 0);
    const col = document.createElement("div");
    col.className = "chart-column";
    col.style.flexGrow = String(b.minutes);
    col.title =
      label(b.start_ms) +
      " | " +
      legends.map((l, j) => l + ": " + duration(v[j])).join(" | ");
    col.setAttribute("aria-label", col.title);
    col.setAttribute("role", "img");
    for (let j = 0; j < 3; j++) {
      const piece = document.createElement("span");
      piece.className = "segment s" + j;
      piece.style.flex = String(sum ? v[j] / sum : 0);
      col.append(piece);
    }
    track.append(col);
  }
  const legend = document.createElement("div");
  legend.className = "chart-legend";
  legends.forEach((l, i) => {
    const tag = document.createElement("span");
    const dot = document.createElement("i");
    dot.className = "s" + i;
    tag.append(dot, document.createTextNode(l + ": " + duration(total[i])));
    legend.append(tag);
  });
  const times = document.createElement("div");
  times.className = "chart-times";
  if (buckets.length) {
    const start = document.createElement("span");
    start.textContent = label(buckets[0].start_ms);
    const end = document.createElement("span");
    end.textContent = label(
      buckets[buckets.length - 1].start_ms +
        buckets[buckets.length - 1].minutes * minute,
    );
    times.append(start, end);
  }
  section.append(head, track, times, legend);
  parent.append(section);
}
export function renderHistory(data, parent, removePower) {
  parent.replaceChildren();
  const buckets = data.buckets;
  for (const r of rows) {
    const values = buckets.map((b) => [
      b[r.up],
      b[r.down],
      Math.max(0, b.minutes - b[r.up] - b[r.down]),
    ]);
    const observed = values.reduce((a, v) => a + v[0] + v[1], 0);
    const reachable = values.reduce((a, v) => a + v[0], 0);
    const summary = historySummary(reachable, observed, r.good);
    chart(
      parent,
      r.label,
      buckets,
      values,
      [r.good, r.bad, "Sem evidência"],
      summary,
    );
  }
  chart(
    parent,
    "Energia elétrica",
    buckets,
    buckets.map((b) => [
      0,
      b.power_outage_ms / minute,
      Math.max(0, b.minutes - b.power_outage_ms / minute),
    ]),
    [
      "Energia confirmada por sensor (não instalado)",
      "Queda anotada",
      "Não confirmada",
    ],
  );
  const resets = document.createElement("p");
  resets.className = "muted";
  resets.textContent =
    "Reinicializações observadas: " +
    buckets.reduce((a, b) => a + b.reboots, 0) +
    ". Reinicialização não comprova falta de energia.";
  parent.append(resets);
  const log = document.createElement("div");
  const gapTitle = document.createElement("h3");
  gapTitle.textContent = "Lacunas de comunicação";
  log.append(gapTitle);
  if (!data.gaps?.length) {
    const p = document.createElement("p");
    p.className = "muted";
    p.textContent = "Nenhuma lacuna encerrada registrada no período.";
    log.append(p);
  }

  for (const gap of data.gaps || []) {
    const p = document.createElement("p");
    p.className = "power-entry";
    p.textContent =
      label(gap.last_seen_ms) +
      " a " +
      label(gap.returned_ms) +
      (gap.reboot_observed
        ? " | Reinicialização observada na volta; causa indeterminada"
        : " | Causa indeterminada");
    log.append(p);
  }

  for (const event of data.power_events) {
    const p = document.createElement("p");
    p.className = "power-entry";
    p.textContent =
      "Queda anotada: " + label(event.start_ms) + " a " + label(event.end_ms);
    if (removePower) {
      const button = document.createElement("button");
      button.textContent = "Remover";
      button.addEventListener("click", () => removePower(event.id));
      p.append(" ", button);
    }
    log.append(p);
  }
  renderBoots(log, data.boot_events || []);
  parent.append(log);
}
export function exportHistory(data) {
  const columns = [
    "start_ms",
    "minutes",
    "observed",
    "pc_up",
    "pc_down",
    "gateway_up",
    "gateway_down",
    "internet_up",
    "internet_down",
    "reboots",
    "power_outage_ms",
  ];
  const csv = [
    columns.join(","),
    ...data.buckets.map((b) =>
      columns
        .map((k) => (k === "start_ms" ? new Date(b[k]).toISOString() : b[k]))
        .join(","),
    ),
  ].join("\n");
  const url = URL.createObjectURL(
    new Blob([csv], { type: "text/csv;charset=utf-8" }),
  );
  const a = document.createElement("a");
  a.href = url;
  a.download = "home-agent-" + data.days + "d.csv";
  a.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}
