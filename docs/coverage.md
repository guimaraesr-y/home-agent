# Cobertura de testes

[Documentação](README.md) · [Desenvolvimento](development.md)

## Como medir

Execute com uv, G++ e o gcov da mesma versão disponíveis no PATH:

```sh
uv sync --locked
uv run --locked python tools/coverage_check.py
```

O relatório XML e JSON fica em build/coverage, ignorado pelo Git. O CI publica os relatórios como artefatos e falha abaixo dos limites mínimos. C++ mede linhas e branches; Python mede linhas e branches em conjunto (coverage.py).

| Escopo | Limite |
| --- | --- |
| Módulos C++ instrumentados no host | 95% de linhas e 70% de branches |
| Ferramentas Python | 90% de cobertura combinada |

O runner usa objetos e dados de cobertura novos a cada execução. Ele verifica a presença dos sete módulos C++ esperados, evitando aprovar um relatório vazio ou incompleto.

## Resultado local (Windows, GCC 6.3)

| Métrica | Resultado |
| --- | --- |
| Suítes C++ | 12 aprovadas |
| Linhas C++ | 431/431 (100%) |
| Funções C++ | 54/54 (100%) |
| Branches C++ | 422/468 (90,2%) |
| Python | 95% combinada (384 instruções e 98 branches medidos) |

Antes desta revisão, o Python tinha 28% de cobertura combinada com os oito testes existentes. Os novos testes de CLI e simulação da bancada elevam a cobertura sem acessar o dispositivo. As métricas C++ podem variar conforme a versão do compilador; o escopo e os limites continuam os mesmos.

## O que está incluído

- Construção e validação de Magic Packet e MAC.
- Política de religamento, estado, backoff, recuperação, rollover de temporizador.
- Registros persistentes, CRC, gerações e migração de modo.
- Armazenamento redundante com falhas de montagem, leitura, escrita, formatação, renomeação e recuperação.
- OTA: autenticação, upload parcial, duplicado, limite de tamanho, aborto, falhas do updater e limpeza.
- Rede do agente: reconex?o, backoff, portal de configura??o, prazos e rollover de rel?gio.
- ICMP: resposta válida, resposta inválida, timeout, falhas de alocação/envio e liberação de recursos.
- Python: CLI, autenticação, validação de destino, assinatura, ferramentas de qualidade e cenários de integração simulados.

As fakes reproduzem interfaces do SDK para testar a lógica, não o comportamento elétrico, a flash física ou a criptografia interna do ESP. O teste Python verifica assinaturas reais via OpenSSL.

## Limites

O sketch home_agent.ino, os módulos agent*.cpp/agent*.h (orquestração de Wi-Fi, HTTP, UDP, GPIO e boot) e bibliotecas Arduino/SDK não estão no percentual instrumentado de host. A execução física de 11 verificações, inclusive OTA válida/inválida e retenção de configuração, complementa a medição, mas não representa cobertura de linhas. O código C++ compilado para ESP8266 também é verificado separadamente no CI. As branches artificiais de exceção do compilador são excluídas pelo gcovr; o runner de cobertura é excluído da medição Python por ser infraestrutura de relatório.

O desligamento real do PC com 0.3.0, falhas físicas de rede e interrupção de OTA permanecem no [checklist de aceite](acceptance.md).
