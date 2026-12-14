# Home Agent

Agente domÃ©stico para ESP8266. Permite enviar Wake-on-LAN manualmente pela rede local ou manter um PC disponÃ­vel por meio de religamento automÃ¡tico com recuperaÃ§Ã£o progressiva.

## Estado (0.3.0)
- Firmware local: Wi-Fi 2,4 GHz, portal de configuraÃ§Ã£o protegido, recuperaÃ§Ã£o de conexÃ£o, ICMP/TCP com verificaÃ§Ã£o MAC via ARP, polÃ­tica automÃ¡tica, configuraÃ§Ã£o persistente, diagnÃ³stico e atualizaÃ§Ã£o OTA com assinatura RSA/SHA-256.
- Cloudflare, MCP remoto e dashboard em nuvem ainda nÃ£o foram implementados.
- Esta versÃ£o requer validaÃ§Ã£o fÃ­sica. NÃ£o confundir compilaÃ§Ã£o e testes de host com teste de boot real do PC.

## InstalaÃ§Ã£o inicial (USB)
1. Instale Arduino CLI/IDE, core ESP8266 3.1.2 (https://arduino.esp8266.com/stable/package_esp8266com_index.json) e WiFiManager 2.0.17.
2. Copie firmware/home_agent/config.example.h para firmware/home_agent/config.local.h. Defina uma senha de setup exclusiva de 8â€“63 caracteres, um token aleatÃ³rio com pelo menos 32 caracteres, MAC/IP do PC e portas de monitoramento. Deixe o SSID vazio para usar o portal.
3. Confirme a placa e o layout. O ESP8266EX testado possui 4 MB; perfil usado: esp8266:esp8266:nodemcuv2:eesz=4M2M. FaÃ§a backup integral antes da primeira gravaÃ§Ã£o; nÃ£o apague toda a flash durante upgrades.
4. Opcional: configure a chave pÃºblica OTA antes de compilar (veja docs/ota.md). Sem chave pÃºblica vÃ¡lida, OTA fica desativado.
5. Compile e grave:
```sh
arduino-cli compile --fqbn esp8266:esp8266:nodemcuv2:eesz=4M2M --output-dir build firmware/home_agent
arduino-cli upload --port COM3 --fqbn esp8266:esp8266:nodemcuv2:eesz=4M2M --input-dir build firmware/home_agent
```
6. Se nÃ£o houver credenciais Wi-Fi salvas, conecte o celular ao AP HomeAgent-Setup-<chipid>, usando HOME_SETUP_PASSWORD. Abra http://192.168.4.1 e configure sua rede 2,4 GHz. O portal dura cinco minutos. Para reabrir com a placa jÃ¡ ligada, segure o botÃ£o FLASH (GPIO0) por trÃªs segundos, sem reiniciar a placa; nÃ£o segure durante o boot. Para firmware com SSID fixo, altere o header local.
7. O monitor serial (115200 baud) informa o IP. Alimente o ESP com carregador USB independente do PC. Reserve os IPs do PC e ESP no DHCP do roteador.

## Controle pela LAN
O CLI usa Python 3 sem dependÃªncias externas. Informe o token quando solicitado ou por HOME_AGENT_TOKEN (nÃ£o o grave no histÃ³rico). Substitua IP_ESP pelos dados do agente:
```sh
python tools/home_agent.py IP_ESP health
python tools/home_agent.py IP_ESP diagnostics
python tools/home_agent.py IP_ESP wake
python tools/home_agent.py IP_ESP mode auto
python tools/home_agent.py IP_ESP mode manual
python tools/home_agent.py IP_ESP config IP_PC MAC_PC 445 --alternate-port 0
```
O modo Ã© manual por padrÃ£o, e o modo escolhido Ã© persistido. Altere o alvo somente em modo manual. Porta alternativa 0 desabilita o segundo teste TCP. A mudanÃ§a de configuraÃ§Ã£o Ã© limitada a uma a cada cinco segundos (manual pode interromper imediatamente). O retorno de wake confirma transmissÃ£o local, nÃ£o o boot.

## PolÃ­tica automÃ¡tica
Verifica o PC a cada 15 s. ICMP ou uma das portas TCP deve responder e o MAC observado no ARP deve corresponder ao alvo. Uma falha de rede ou conflito de identidade Ã© estado desconhecido; nÃ£o aciona automaticamente. TrÃªs observaÃ§Ãµes consecutivas de indisponibilidade disparam a primeira tentativa. A ausÃªncia de resposta nÃ£o comprova que a mÃ¡quina estÃ¡ desligada. ApÃ³s enviar: espera 1, 2, 5, 10 e 15 minutos (mÃ¡ximo de 15 minutos), repetindo enquanto estiver indisponÃ­vel. Falhas de envio tÃªm backoff separado de 15/30/60 segundos. TrÃªs respostas positivas consecutivas encerram o incidente. Desabilite o modo automÃ¡tico antes de desligar o PC intencionalmente.

A configuraÃ§Ã£o usa dois registros LittleFS com CRC e geraÃ§Ã£o. A migraÃ§Ã£o lÃª o modo legado EEPROM somente se nÃ£o houver registros novos; nunca formata uma partiÃ§Ã£o nÃ£o vazia automaticamente. Em caso de falha de escrita o modo automÃ¡tico Ã© desativado em RAM e a API retorna 503; a configuraÃ§Ã£o anterior pode continuar gravada, portanto confirme a persistÃªncia antes de reiniciar. NÃ£o atualize o layout da flash sem backup. Se o armazenamento nÃ£o montar, a API mostra storage_ready=false e o modo automÃ¡tico permanece desativado.

## Qualidade de código

Os formatadores e linters ficam fixados em requirements-dev.txt. C/C++ e Arduino (.ino) usam clang-format (estilo Google, 2 espaços, 100 colunas, chaves explicitas) e cpplint; Python usa Ruff (formatação, imports e regras de lint, 100 colunas). O runner atua apenas em arquivos rastreados pelo Git, sem tocar em configurações privadas, chaves, binários ou dependências.

```sh
python -m venv .local/quality-venv
# Linux/macOS:
.local/quality-venv/bin/python -m pip install -r requirements-dev.txt
.local/quality-venv/bin/python tools/quality.py --fix
.local/quality-venv/bin/python tools/quality.py
```

No Windows, use `.local/quality-venv/Scripts/python.exe` nos mesmos comandos. `--fix` formata e aplica correções seguras; sem argumentos, apenas verifica. O GitHub Actions executa a verificação de qualidade antes de considerar o projeto validado. O lint de C/C++ é de estilo; compilação e testes com avisos tratados como erros continuam obrigatórios.

## Testes
```sh
for test in tests/*_test.cpp; do g++ -std=c++11 -Wall -Wextra -Werror -I tests/fakes "$test" -o /tmp/home-agent-test && /tmp/home-agent-test || exit 1; done
python -m unittest discover -s tests -p 'test_*.py'
```
Smoke test fÃ­sico, sem desligar o PC: python tools/hardware_check.py IP_ESP --wake.
Veja docs/acceptance.md para a matriz de testes fÃ­sicos e docs/ota.md para atualizaÃ§Ã£o.

## SeguranÃ§a
HTTP local com Bearer token nÃ£o oferece confidencialidade. Use somente LAN confiÃ¡vel, sem redirecionar portas ou expor Ã  internet. OTA exige token e imagem assinada, mas nÃ£o protege contra captura do token/binÃ¡rio na LAN nem rollback para uma imagem antiga assinada. BinÃ¡rios personalizados podem conter credenciais; nÃ£o os publique. NÃ£o hÃ¡ execuÃ§Ã£o arbitrÃ¡ria de comandos.
