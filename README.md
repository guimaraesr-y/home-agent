# Home Agent

Agente dom?stico independente para ESP8266. Primeiro objetivo: ligar um computador por Wake-on-LAN sem depender de uma TV ou de outro computador ligado.

## Estado
- Firmware inicial: conex?o Wi-Fi, API HTTP local com autentica??o Bearer e envio de Magic Packet para um MAC configurado.
- Provisionamento Wi-Fi por navegador e modo autom?tico local implementados. Cloudflare, MCP, dashboard e OTA ainda planejados.
- A API HTTP local n?o usa TLS; usar somente em LAN confi?vel, nunca expor por port forwarding.

## Desenvolvimento (Windows)
Placa detectada: ESP8266EX, conversor CH340, COM3. O perfil inicial ? NodeMCU 1.0 (provis?rio: confirmar tamanho da flash e modelo da placa antes de gravar).
1. Instale o core ESP8266 3.1.2 e a biblioteca WiFiManager 2.0.17 no Arduino IDE (URL: https://arduino.esp8266.com/stable/package_esp8266com_index.json).
2. Copie firmware/home_agent/config.example.h para firmware/home_agent/config.local.h; configure uma senha exclusiva de setup, token aleat?rio de pelo menos 32 caracteres, MAC Ethernet, IP e porta de monitoramento do PC. Deixe o SSID vazio para configurar a rede Wi-Fi 2,4 GHz pelo navegador.
3. Abra firmware/home_agent/home_agent.ino, selecione a placa apropriada e compile. N?o grave at? confirmar o perfil e fazer backup se houver firmware a preservar.
4. Abra o monitor serial a 115200 baud. Se aparecer HomeAgent-Setup, conecte-se ? rede protegida pela senha HOME_SETUP_PASSWORD e abra http://192.168.4.1. O portal expira ap?s 5 minutos; reinicie o ESP para tentar novamente. Depois de conectado, o monitor serial informa o IP do ESP.
5. Na LAN, fa?a GET /health ou POST /wake com Authorization: Bearer TOKEN. O retorno 202 confirma somente o envio do pacote, n?o que o computador ligou.

## Testes
O m?dulo de Magic Packet ? C++ independente do Arduino. Compile e execute:
```sh
g++ -std=c++11 -Wall -Wextra -Werror tests/wol_test.cpp -o wol_test
./wol_test
```
O teste de hardware exige a placa e captura UDP na rede. Veja docs/architecture.md e docs/acceptance.md.

## Seguran?a
Nenhuma credencial real no Git. N?o abrir portas no roteador. O agente futuro autentica conex?es HTTPS de sa?da com valida??o de certificado e credenciais individuais, sem executar shell arbitr?rio.

## Pol?tica de religamento (0.2.1)

Manual por padr?o; POST /mode?mode=auto ou /mode?mode=manual com o mesmo Bearer token altera o modo em execu??o. A partir da vers?o 0.2.1, a escolha via API ? gravada na EEPROM emulada e restaurada ap?s reiniciar. HOME_AUTO_DEFAULT vale apenas para flash sem registro. Um registro inv?lido diferente de flash virgem retorna ao modo manual; uma falha de escrita retorna HTTP 503 e desativa o modo autom?tico em execu??o. N?o h? grava??o peri?dica da flash. O campo mode_persisted indica se existe registro v?lido ou se a grava??o foi bem-sucedida. O ESP verifica uma porta TCP configurada a cada 15 segundos. Tr?s falhas consecutivas disparam a primeira tentativa, no m?ximo tr?s por incidente, com 60 segundos de intervalo. Uma resposta bem-sucedida rearma a pol?tica; perda de Wi-Fi n?o dispara pacotes. A aus?ncia de resposta TCP indica indisponibilidade, n?o prova desligamento. Reserve o IP do PC no DHCP e valide um servi?o est?vel antes de habilitar o autom?tico. Desabilite o autom?tico antes de desligar intencionalmente.

A API local n?o usa TLS. Controle remoto via internet ainda n?o implementado; n?o redirecione portas. O bin?rio cont?m credenciais locais e n?o deve ser publicado.
