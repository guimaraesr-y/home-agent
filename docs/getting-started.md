# Instalação e configuração

[Documentação](README.md) · [Operação](usage.md)

## 1. Hardware e rede

- ESP8266EX, perfil NodeMCU com 4 MB de flash (layout 4M2M validado).
- Fonte USB independente do PC; a placa precisa permanecer alimentada quando ele estiver desligado.
- Wi-Fi de 2,4 GHz e Ethernet no PC. Reserve os IPs do ESP e do PC no DHCP do roteador.
- Wake-on-LAN habilitado na BIOS (wake por PCIe e ErP desativado, conforme a placa) e no adaptador de rede. Se houver problemas após desligamento, verifique a inicialização rápida do Windows.

## 2. Ferramentas

Instale Git, [uv](https://docs.astral.sh/uv/getting-started/installation/), Arduino CLI e OpenSSL. Na raiz do repositório:

```sh
uv sync --locked
arduino-cli core update-index --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli core install esp8266:esp8266@3.1.2 --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli lib install WiFiManager@2.0.17
```

## 3. Configuração privada

Copie `firmware/home_agent/config.example.h` para `firmware/home_agent/config.local.h` e configure:

| Campo | Valor |
| --- | --- |
| `HOME_SETUP_PASSWORD` | Senha exclusiva de 8 a 63 caracteres. |
| `HOME_API_TOKEN` | Token aleatório de pelo menos 32 caracteres. |
| `HOME_TARGET_MAC` | MAC Ethernet do PC. |
| `HOME_TARGET_IP` | IP reservado do PC. |
| `HOME_TARGET_PORT` | Porta TCP principal, padrão 445. |
| `HOME_TARGET_ALT_PORT` | Porta alternativa (0 desabilita). |
| `HOME_AUTO_DEFAULT` | false por padrão. |
| `HOME_WIFI_SSID` / `HOME_WIFI_PASSWORD` | Deixe vazios para configurar pelo portal. |

O header local é ignorado pelo Git. Para habilitar OTA, prepare a chave pública antes de compilar: [guia OTA](ota.md). Não regenere chaves existentes.

## 4. Compilar e gravar

Confirme a placa e a porta serial. Faça backup integral da flash antes da primeira gravação. Não apague a flash inteira durante upgrades.

```sh
arduino-cli board list
arduino-cli compile --fqbn esp8266:esp8266:nodemcuv2:eesz=4M2M --output-dir build firmware/home_agent
arduino-cli upload --port COM3 --fqbn esp8266:esp8266:nodemcuv2:eesz=4M2M --input-dir build firmware/home_agent
```

Troque COM3 pela porta real (por exemplo, COM4 no Windows ou /dev/ttyUSB0 no Linux). Use o mesmo layout em futuras atualizações.

## 5. Conectar e validar

Se não houver credenciais salvas, conecte o celular ao AP `HomeAgent-Setup-<chipid>`, informe a senha de setup e abra http://192.168.4.1. Configure o Wi-Fi de 2,4 GHz. O portal expira em cinco minutos.

Para reabrir o portal com a placa já ligada, mantenha FLASH (GPIO0) pressionado por três segundos; não mantenha pressionado durante o boot. Com SSID fixo compilado, altere o header local em vez do portal.

O monitor serial a 115200 baud informa o IP. Confira o diagnóstico e depois alimente o ESP por uma fonte independente.

```sh
uv run --locked python tools/home_agent.py IP_ESP diagnostics
```

Siga para [operação e API](usage.md).
