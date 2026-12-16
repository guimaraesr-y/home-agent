<div align="center">

<img src="docs/assets/home-agent-cover.webp" alt="Home Agent — Wake-on-LAN, recuperação automática, API local e OTA assinada" width="100%">

# Home Agent

**Seu computador disponível quando você precisar.**

Agente doméstico baseado em ESP8266 para ligar um PC pela rede local,
recuperar sua disponibilidade automaticamente e atualizar o firmware com segurança.

![Firmware](https://img.shields.io/badge/firmware-0.3.0-0891b2)
![ESP8266](https://img.shields.io/badge/ESP8266-Arduino-007D9C)
![Python](https://img.shields.io/badge/Python-3.11%2B-3776AB)
![uv](https://img.shields.io/badge/uv-dependencies-6E56CF)

[Instalação](docs/getting-started.md) · [Operação](docs/usage.md) · [OTA](docs/ota.md) · [Desenvolvimento](docs/development.md) · [Arquitetura](docs/architecture.md)

</div>

---

## O que é o Home Agent?

O ESP fica conectado ao Wi-Fi de 2,4 GHz e alimentado por uma fonte USB independente do computador. Ele pode enviar um Magic Packet Wake-on-LAN sob demanda ou monitorar o PC e tentar religá-lo automaticamente quando estiver indisponível.

| Recurso | Descrição |
| --- | --- |
| Wake-on-LAN | Acionamento manual pela API ou CLI local. |
| Recuperação automática | Monitoramento ICMP/TCP, verificação MAC e tentativas progressivas. |
| Persistência | Configuração redundante em LittleFS com CRC e recuperação de registros. |
| Wi-Fi | Portal protegido e reconexão automática. |
| OTA assinada | Atualização pela LAN com token e assinatura RSA/SHA-256. |
| Diagnóstico | Estado do PC, sinal Wi-Fi, memória, tentativas e persistência. |

## Como funciona

```mermaid
flowchart LR
    Client["CLI / API local"] -->|"HTTP autenticado"| ESP["ESP8266<br/>alimentação independente"]
    ESP -->|"ICMP / TCP + ARP"| PC["PC via Ethernet"]
    ESP -->|"Magic Packet UDP"| PC
    ESP <-->|"Configuração A/B"| FS["LittleFS"]
    Firmware["Firmware assinado"] -->|"OTA pela LAN"| ESP
```

O modo automático permanece salvo quando a energia acaba. Uma ausência de resposta indica indisponibilidade, não comprova que o PC está desligado.

## Início rápido

**Pré-requisitos:** ESP8266 (perfil de 4 MB validado), fonte USB independente, rede Wi-Fi de 2,4 GHz, PC com Ethernet e Wake-on-LAN habilitado. Para desenvolver, instale Git, Arduino CLI, OpenSSL e [uv](https://docs.astral.sh/uv/getting-started/installation/).

1. Configure o dispositivo seguindo o [guia de instalação](docs/getting-started.md).
2. Grave o firmware inicialmente via USB.
3. Configure o Wi-Fi pelo portal do ESP e descubra seu IP.
4. Na raiz do repositório, use:

```sh
uv sync --locked
uv run --locked python tools/home_agent.py IP_ESP diagnostics
uv run --locked python tools/home_agent.py IP_ESP wake
uv run --locked python tools/home_agent.py IP_ESP mode auto
```

Substitua `IP_ESP` pelo endereço do dispositivo. O CLI solicita o token quando necessário. Para desligar o PC intencionalmente sem religamento automático, escolha `mode manual`.

> [!IMPORTANT]
> A API é local e usa HTTP sem TLS. Não exponha a porta do ESP à internet. A integração em nuvem e o MCP remoto ainda não estão implementados.

## Documentação

| Guia | Conteúdo |
| --- | --- |
| [Instalação](docs/getting-started.md) | Hardware, BIOS, configuração, compilação e primeira gravação. |
| [Operação e API](docs/usage.md) | CLI, endpoints, diagnóstico e política automática. |
| [Atualização OTA](docs/ota.md) | Chaves, assinatura, atualização e recuperação. |
| [Desenvolvimento](docs/development.md) | uv, lint, formatação, testes e CI. |
| [Arquitetura](docs/architecture.md) | Componentes, armazenamento e próximos passos. |
| [Painel e monitoramento](docs/cloud.md) | PWA, API, sondagem LAN e integração Cloudflare (candidato). |
| [Cobertura](docs/coverage.md) | Métricas, limites e execução instrumentada. |
| [Validação](docs/acceptance.md) | Checklist físico e critérios de aceite. |
| [Relatório 0.3.0](docs/review-0.3.0.md) | Evidências dos testes e limitações conhecidas. |
| [Índice de documentação](docs/README.md) | Organização dos guias. |

## Estado do projeto

A versão **0.3.0** passou nos testes de integração física USB/OTA, persistência e reconexão Wi-Fi. O modo automático foi preservado após um desligamento físico do ESP. O religamento do PC após desligamento foi confirmado na versão anterior; o teste equivalente com a versão atual foi adiado.

| Validação | Estado |
| --- | --- |
| Testes C++ e Python | 11 suítes C++ e 29 testes Python |
| Cobertura instrumentada | C++: 100% de linhas / 89,2% de branches (7 módulos no host); Python: 95% combinada |
| Integração física do ESP | 11 verificações aprovadas |
| OTA assinada e rejeição de imagens inválidas | Validada |
| Recuperação de energia do ESP | Validada |
| CI hospedado | Qualidade, testes de host e compilação do firmware aprovados no PR #6 |
| Painel e monitoramento Cloudflare | Candidato implementado; deploy e validação física pendentes |

## Estrutura

```text
home-agent/
├── firmware/home_agent/   Sketch Arduino, configuração e src/ por responsabilidade
├── tools/                 CLI, assinatura, qualidade e testes físicos
├── tests/                 Testes C++ e Python
├── docs/                  Guias, arquitetura e evidências
├── pyproject.toml         Configuração Python e dependências
└── uv.lock                Resolução reproduzível das dependências
```

## Segurança

As credenciais locais, chaves privadas e binários personalizados nunca devem ser versionados. O firmware não executa comandos arbitrários. A OTA valida a assinatura, mas ainda não oferece proteção contra rollback de versões antigas nem recuperação automática de um firmware que não inicialize. Consulte o [guia OTA](docs/ota.md).

<div align="center">

**Home Agent** · Um agente local, pequeno e autônomo.

</div>

### Painel 0.4.0

Consulte [controle remoto, sessao e historico](docs/control-history.md) para os novos recursos, limites e criterios de aceite.

### Inventario da rede 0.5.0

[Descoberta de dispositivos e inventario do roteador](docs/network-inventory.md).
