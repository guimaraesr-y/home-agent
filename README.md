# Home Agent

Agente dom?stico independente para ESP8266. Primeiro objetivo: ligar um computador por Wake-on-LAN sem depender de uma TV ou de outro computador ligado.

## Estado
- Firmware inicial: conex?o Wi-Fi, API HTTP local com autentica??o Bearer e envio de Magic Packet para um MAC configurado.
- Provisionamento por navegador, Cloudflare, MCP, dashboard e OTA: planejados, n?o implementados.
- A API HTTP local n?o usa TLS; usar somente em LAN confi?vel, nunca expor por port forwarding.

## Desenvolvimento (Windows)
Placa detectada: ESP8266EX, conversor CH340, COM3. O perfil inicial ? NodeMCU 1.0 (provis?rio: confirmar tamanho da flash e modelo da placa antes de gravar).
1. Instale o core ESP8266 no Arduino IDE (URL: https://arduino.esp8266.com/stable/package_esp8266com_index.json).
2. Copie firmware/home_agent/config.example.h para firmware/home_agent/config.local.h; configure a rede Wi-Fi 2,4 GHz, um token aleat?rio de pelo menos 32 caracteres e o MAC Ethernet do PC.
3. Abra firmware/home_agent/home_agent.ino, selecione a placa apropriada e compile. N?o grave at? confirmar o perfil e fazer backup se houver firmware a preservar.
4. Abra o monitor serial a 115200 baud para descobrir o endere?o IP do ESP.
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
