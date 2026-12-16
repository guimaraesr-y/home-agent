# Painel e monitoramento doméstico

Primeira entrega: um painel de leitura, sem MCP, sem abrir portas no roteador e sem depender de um PC ligado. O ESP continua executando Wake-on-LAN localmente. O transporte Cloudflare é opt-in e ainda precisa de validação física.

## Arquitetura

- Firmware: sondagem local do gateway e até quatro alvos conhecidos (ICMP ou TCP), uma sondagem por intervalo de 10 segundos, sem descoberta automática.
- GET /monitoring: diagnóstico local autenticado, sem MAC, IP, credenciais ou informações desnecessárias na telemetria.
- Worker: POST /api/device/heartbeat (token do dispositivo), GET /api/dashboard (token do painel). Tokens separados, payload limitado a 4 KiB e validado.
- D1: snapshot recente e histórico de até 200 mudanças, retornando até 50 no painel. Heartbeat normal a cada 30 segundos; após 90 segundos sem comunicação o painel marca o estado como desconhecido.
- PWA: painel responsivo, manifesto, ícones, demonstração explicitamente ilustrativa e fallback offline. O token fica apenas na memória da página; API e telemetria nunca são armazenadas no service worker.

A resposta ICMP/TCP não confirma que um dispositivo está desligado ou que sua identidade é a esperada. Apenas o monitor principal de Wake-on-LAN continua usando a verificação MAC. A resposta do gateway não comprova acesso à internet; o heartbeat prova somente acesso ao Worker.

## Desenvolvimento

Requer Node 22.19+ (CI usa 22.23.2). Dentro de cloud:

```sh
npm ci
npm run check
npm test
npm run build
npm run test:runtime
```

Os testes de runtime usam Miniflare/workerd, D1 local e a build real do frontend. Para incluir o navegador, instale Chromium com `npx playwright-core install chromium`, defina HOME_AGENT_BROWSER_TEST=1 e repita test:runtime. BROWSER_EXECUTABLE pode apontar para Chrome local. Prints de teste ficam em .cloudflare/, ignorados pelo Git.

## Preparação do deploy (não executado neste ciclo)

Use o CLI cf declarado no package.json, com conta e nomes de recursos dedicados. Não reaproveite recursos de outros projetos. Provisione o D1, aplique a migration 0001 e configure dois tokens aleatórios independentes, com pelo menos 32 caracteres no formato base64url. Consulte `npx cf d1 --help`, `npx cf d1 migrations apply --help` e `npx cf workers secrets --help` para os comandos da versão instalada. Nunca use os valores de .dev.vars.example. Valide o ambiente com dados sintéticos antes de cadastrar o dispositivo real. O frontend e a API são servidos pelo mesmo Worker.

## Configuração do ESP (candidato)

No config.local.h, pode-se definir HOME_MONITOR_TARGETS com até quatro entradas {id, IP, porta}; 0 usa ICMP, porta não zero usa TCP. IDs únicos: a-z, 0-9, hífen e underscore, até 24 caracteres. Os alvos devem pertencer à sub-rede atual; não há varredura. O gateway é monitorado automaticamente.

Copie cloud.example.h para cloud.local.h somente após confirmar o hostname HTTPS e a cadeia de confiança do Worker. Use o token exclusivo do dispositivo e o certificado raiz verificado. O header privado é ignorado pelo Git. O firmware não usa setInsecure, não segue redirects e não aceita comandos da nuvem. Ele aguarda relógio NTP utilizável e disponibilidade de heap, limitando a taxa de tentativas com backoff de até cinco minutos. O SDK pode bloquear durante DNS/TCP/TLS; a estabilidade, tempos reais, memória e recuperação offline precisam ser medidos no hardware antes de habilitar o transporte permanentemente.

## Próximos critérios de aceite

- Worker/D1 implantados com tokens separados, sem dados de teste no banco de produção.
- Firmware assinado com CA verificada e teste de OTA com recuperação USB disponível.
- Heartbeat real do ESP, autenticação correta, rejeição de certificados inválidos e telemetria do gateway.
- Medição de heap mínimo, tempo de TLS e impacto nos prazos de Wake-on-LAN durante falhas de internet.
- Só depois: comandos remotos com validade, deduplicação, autorização e confirmação de resultado; histórico de uptime, alertas e configuração de alvos pelo painel.

Nenhum deploy de produção ou atualização física foi realizado nesta etapa. O binário instalado anteriormente permanece em operação.

> Atualizacao 0.4.0: consulte [controle remoto e historico](control-history.md) para o protocolo de comandos, sessao e migration 0002.
