# Operação e API local

[Documentação](README.md) · [Instalação](getting-started.md)

## CLI

Execute na raiz do repositório. O CLI solicita o token ou lê a variável de ambiente HOME_AGENT_TOKEN. Não grave o token no histórico do terminal.

```sh
uv run --locked --no-dev python tools/home_agent.py IP_ESP health
uv run --locked --no-dev python tools/home_agent.py IP_ESP diagnostics
uv run --locked --no-dev python tools/home_agent.py IP_ESP wake
uv run --locked --no-dev python tools/home_agent.py IP_ESP mode auto
uv run --locked --no-dev python tools/home_agent.py IP_ESP mode manual
uv run --locked --no-dev python tools/home_agent.py IP_ESP config IP_PC MAC_PC 445 --alternate-port 0
```

Altere o alvo apenas no modo manual. O modo escolhido é persistido. A mudança de configuração é limitada a uma a cada cinco segundos; o modo manual pode interromper imediatamente. O retorno de wake confirma transmissão local, não boot.

## Endpoints

Todos exigem `Authorization: Bearer <token>`. A API usa HTTP local na porta 80, sem TLS.

| Método | Caminho | Função |
| --- | --- | --- |
| GET | /health | Estado resumido. |
| GET | /diagnostics | Estado, alvo, persistência, memória e sinal Wi-Fi. |
| POST | /wake | Envia Magic Packet (202). |
| POST | /mode?mode=auto | Ativa o modo automático. |
| POST | /mode?mode=manual | Desativa o modo automático. |
| POST | /config | Configura ip, mac, port, alternate_port (form-urlencoded). |
| POST | /ota | Recebe firmware assinado (multipart, campo firmware). |

Erros comuns: 401 (token incorreto), 400 (parâmetro inválido), 409 (modo/alvo incompatível), 429 (limitação de frequência), 503 (falha de persistência/envio ou OTA desabilitada).

## Política automática

- A cada 15 segundos, verifica ICMP ou uma das portas TCP e confirma a identidade MAC via ARP.
- Três observações consecutivas de indisponibilidade acionam a primeira tentativa.
- Intervalos após envios: 1, 2, 5, 10 e 15 minutos, mantendo 15 minutos como máximo. Falhas de envio têm intervalo próprio de 15/30/60 segundos.
- Três respostas positivas consecutivas encerram o incidente.
- Perda de Wi-Fi ou conflito de identidade retorna estado desconhecido, sem acionamento automático.

A ausência de resposta não comprova que o PC está desligado. Desabilite o modo automático antes de desligá-lo intencionalmente.

## Diagnóstico e recuperação

Consulte os campos `mode_persisted`, `storage_ready`, `pc_observation`, `state`, `attempts`, `send_failures`, `retry_ms`, `ota_enabled`, `rssi` e `free_heap`.

O envio manual também exige que o alvo pertença à sub-rede atual. Um alvo incompatível retorna 409.

O armazenamento usa dois registros LittleFS com CRC e geração. A migração lê a EEPROM legada somente se não houver registros novos. Nunca formata automaticamente uma partição desconhecida não vazia. Em caso de erro de escrita, o modo automático é desativado em RAM e a API retorna 503; a configuração anterior pode continuar gravada. Após uma gravação incerta, ambos os registros são relidos antes de confirmar outra alteração. Erros de leitura suspendem a persistência e o modo automático, sem sobrescrever os registros com valores padrão. Confirme a persistência antes de reiniciar. Se o armazenamento não montar, storage_ready=false e modo automático desativado.

Para atualizar o firmware, consulte [OTA assinada](ota.md). Não encaminhe portas do roteador.
