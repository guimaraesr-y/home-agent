# Home Agent

Agente doméstico para ESP8266. Permite enviar Wake-on-LAN manualmente pela rede local ou manter um PC disponível por meio de religamento automático com recuperação progressiva.

## Estado (0.3.0)
- Firmware local: Wi-Fi 2,4 GHz, portal de configuração protegido, recuperação de conexão, ICMP/TCP com verificação MAC via ARP, política automática, configuração persistente, diagnóstico e atualização OTA com assinatura RSA/SHA-256.
- Cloudflare, MCP remoto e dashboard em nuvem ainda não foram implementados.
- Esta versão requer validação física. Não confundir compilação e testes de host com teste de boot real do PC.

## Instalação inicial (USB)
1. Instale Arduino CLI/IDE, core ESP8266 3.1.2 (https://arduino.esp8266.com/stable/package_esp8266com_index.json) e WiFiManager 2.0.17.
2. Copie firmware/home_agent/config.example.h para firmware/home_agent/config.local.h. Defina uma senha de setup exclusiva de 8–63 caracteres, um token aleatório com pelo menos 32 caracteres, MAC/IP do PC e portas de monitoramento. Deixe o SSID vazio para usar o portal.
3. Confirme a placa e o layout. O ESP8266EX testado possui 4 MB; perfil usado: esp8266:esp8266:nodemcuv2:eesz=4M2M. Faça backup integral antes da primeira gravação; não apague toda a flash durante upgrades.
4. Opcional: configure a chave pública OTA antes de compilar (veja docs/ota.md). Sem chave pública válida, OTA fica desativado.
5. Compile e grave:
```sh
arduino-cli compile --fqbn esp8266:esp8266:nodemcuv2:eesz=4M2M --output-dir build firmware/home_agent
arduino-cli upload --port COM3 --fqbn esp8266:esp8266:nodemcuv2:eesz=4M2M --input-dir build firmware/home_agent
```
6. Se não houver credenciais Wi-Fi salvas, conecte o celular ao AP HomeAgent-Setup-<chipid>, usando HOME_SETUP_PASSWORD. Abra http://192.168.4.1 e configure sua rede 2,4 GHz. O portal dura cinco minutos. Para reabrir com a placa já ligada, segure o botão FLASH (GPIO0) por três segundos, sem reiniciar a placa; não segure durante o boot. Para firmware com SSID fixo, altere o header local.
7. O monitor serial (115200 baud) informa o IP. Alimente o ESP com carregador USB independente do PC. Reserve os IPs do PC e ESP no DHCP do roteador.

## Controle pela LAN
O CLI usa Python 3 sem dependências externas. Informe o token quando solicitado ou por HOME_AGENT_TOKEN (não o grave no histórico). Substitua IP_ESP pelos dados do agente:
```sh
python tools/home_agent.py IP_ESP health
python tools/home_agent.py IP_ESP diagnostics
python tools/home_agent.py IP_ESP wake
python tools/home_agent.py IP_ESP mode auto
python tools/home_agent.py IP_ESP mode manual
python tools/home_agent.py IP_ESP config IP_PC MAC_PC 445 --alternate-port 0
```
O modo é manual por padrão, e o modo escolhido é persistido. Altere o alvo somente em modo manual. Porta alternativa 0 desabilita o segundo teste TCP. A mudança de configuração é limitada a uma a cada cinco segundos (manual pode interromper imediatamente). O retorno de wake confirma transmissão local, não o boot.

## Política automática
Verifica o PC a cada 15 s. ICMP ou uma das portas TCP deve responder e o MAC observado no ARP deve corresponder ao alvo. Uma falha de rede ou conflito de identidade é estado desconhecido; não aciona automaticamente. Três observações consecutivas de indisponibilidade disparam a primeira tentativa. A ausência de resposta não comprova que a máquina está desligada. Após enviar: espera 1, 2, 5, 10 e 15 minutos (máximo de 15 minutos), repetindo enquanto estiver indisponível. Falhas de envio têm backoff separado de 15/30/60 segundos. Três respostas positivas consecutivas encerram o incidente. Desabilite o modo automático antes de desligar o PC intencionalmente.

A configuração usa dois registros LittleFS com CRC e geração. A migração lê o modo legado EEPROM somente se não houver registros novos; nunca formata uma partição não vazia automaticamente. Em caso de falha de escrita o modo automático é desativado em RAM e a API retorna 503; a configuração anterior pode continuar gravada, portanto confirme a persistência antes de reiniciar. Não atualize o layout da flash sem backup. Se o armazenamento não montar, a API mostra storage_ready=false e o modo automático permanece desativado.

## Testes
```sh
for test in tests/*_test.cpp; do g++ -std=c++11 -Wall -Wextra -Werror -I tests/fakes "$test" -o /tmp/home-agent-test && /tmp/home-agent-test || exit 1; done
python -m unittest discover -s tests -p 'test_*.py'
```
Smoke test físico, sem desligar o PC: python tools/hardware_check.py IP_ESP --wake.
Veja docs/acceptance.md para a matriz de testes físicos e docs/ota.md para atualização.

## Segurança
HTTP local com Bearer token não oferece confidencialidade. Use somente LAN confiável, sem redirecionar portas ou expor à internet. OTA exige token e imagem assinada, mas não protege contra captura do token/binário na LAN nem rollback para uma imagem antiga assinada. Binários personalizados podem conter credenciais; não os publique. Não há execução arbitrária de comandos.
