# Controle remoto, sessao e historico (0.4.0)

## Sessao do painel

O login usa PANEL_TOKEN apenas no POST /api/session. O Worker gera uma sessao aleatoria de 256 bits, guarda apenas o digest associado ao segredo atual no D1 e emite um cookie __Host-home_agent (HttpOnly, Secure, SameSite=Strict, Path=/, Max-Age=2592000). Validade absoluta de 30 dias. Sair revoga a sessao; trocar PANEL_TOKEN invalida as sessoes anteriores. Nao usar localStorage ou sessionStorage para credenciais. POSTs do painel exigem Origin identica; comandos e historico exigem sessao valida. O bearer do painel continua aceito apenas no GET /api/dashboard para compatibilidade com as ferramentas de diagnostico. DEVICE_TOKEN permanece separado.

## Protocolo de comandos

- Acoes permitidas: wake, auto, manual; nenhuma execucao de shell, acesso arbitrario a GPIO ou desligamento.
- Apenas dispositivo com capacidade control=true e heartbeat recente (90 s) permite cadastrar um comando.
- Um comando ativo por vez. Identificador aleatorio, validade de 120 s, entrega no cabecalho X-Home-Command (id:action:expiry_epoch_seconds) do POST /api/device/heartbeat.
- D1 reivindica atomicamente a entrega, sem reenvio automatico. ESP valida formato, validade e acao, usa a protecao local de sub-rede, rate limit de WOL e persistencia existente.
- O proximo heartbeat reporta ack (id, result). Confirmado significa modo persistido ou pacote enviado, nao boot confirmado. Perda da resposta/ack deixa resultado incerto; comando que nunca foi entregue expira. O painel nao altera o estado de modo de forma otimista.
- A recuperacao local funciona sem nuvem. O transporte continua cooperativo, com operacoes de rede potencialmente bloqueantes. As medidas de tempo/heap na bancada sao obrigatorias antes de ampliar o protocolo.

## Historico

Migration 0002 adiciona minute_samples, commands, sessions e power_events sem apagar snapshot/events. Uma amostra por minuto, retencao de 90 dias; ultimo heartbeat do minuto prevalece. O painel exibe 24 h, 7 dias e 30 dias, em blocos por hora/dia UTC rotulados no fuso do navegador. A cobertura representa minutos amostrados, nao duracao continua comprovada.

- PC: alcancavel, sem resposta ou desconhecido. Sem resposta nao prova que o PC esta desligado.
- Gateway: resposta local; nao prova internet.
- Internet: heartbeat HTTPS bem-sucedido comprova conectividade ao Worker. Em uma falha de entrega, se o gateway responder e dois testes TCP externos (1.1.1.1:443 e 8.8.8.8:443) falharem, o ESP guarda ate 32 minutos amostrados em RAM. A proxima entrega bem-sucedida recupera amostras de ate 24 h. Isso e evidencia de falha de conectividade externa, nao diagnostico do provedor. Uma reinicializacao pode perder o buffer; intervalos sem evidencia ficam desconhecidos. Sem relógio valido, sem Wi-Fi ou sem heap suficiente nao ha prova de falha externa.
- Energia: sem sensor ou alimentacao auxiliar nao se distingue uma queda de energia de outras causas. Lacunas de comunicacao e reducoes de uptime sao indicios de indisponibilidade/reinicio, nunca confirmacao de queda eletrica. Anotacoes manuais de periodos confirmados podem ser adicionadas/removidas; intervalos sobrepostos nao sao contados duas vezes.
- Exportacao CSV dos dados agregados, lacunas recentes e contagem de reinicializacoes. O painel atualiza 24 h a cada cinco minutos; 7/30 dias apenas ao solicitar, para limitar leituras do D1.
- A coleta por minuto inicia com a migration e o Worker atualizado; nao ha reconstrucao ficticia de dados anteriores.

## Ordem de rollout e testes

1. CI: testes host, Worker, browser e compilacao TLS + OTA.
2. Aplicar migration 0002 no D1 dedicado, publicar o Worker com os segredos existentes. Firmware 0.3.0 continua reportando heartbeat, mas comandos ficam desabilitados ate o 0.4.0.
3. Validar sessao real, grafico, D1, rota autenticada e compatibilidade com o firmware anterior.
4. Compilar com configuracao privada existente, assinar e executar OTA somente com autorizacao e recuperacao USB disponivel.
5. Testar confirmacao de modo manual/auto e WOL em bancada. Nao desligar o PC sem coordenacao. Conferir heap, heartbeat, falha e recuperacao de internet, expiracao de comando e preservacao das configuracoes.
6. Para confirmar energia automaticamente: adicionar sensor isolado e alimentacao auxiliar ao ESP/rede, ou fonte independente de telemetria. Notificacoes de incidentes e configuracao remota de alvos sao proximas etapas.

Nao foi executado deploy ou OTA neste ciclo.

## 0.4.1: diagnostico de inicializacao

Migration 0003 adiciona boot_events (retencao de 90 dias, preservando o boot corrente). O ESP envia um identificador de boot aleatorio de 64 bits e o motivo de reset retornado pelo SDK, sem expor identificador fisico ou dados de falha sensiveis. O backend registra cada boot uma vez, com hora de primeira observacao e estimativa de inicio apenas para uptime inferior a um dia; esse horario e aproximado e nao substitui medicao eletrica. Quando ambos os snapshots tem identificador, a mudanca de boot detecta reinicio mesmo quando o novo uptime e maior que o anterior, sem confundir rollover de millis com reset. Firmware antigo continua usando a heuristica anterior.

Motivos: inicializacao por alimentacao, reset externo, watchdog de hardware/software, excecao, reinicio de software, deep sleep, desconhecido. Inicializacao por alimentacao indica o que o SDK reportou, nao a causa eletrica da residencia. Um desligamento manual, desconexao USB ou falha na fonte pode produzir o mesmo relato. Software restart pode ser OTA, mas nao prova atualizacao. O painel mostra a causa atual e a lista de boots observados no periodo. Nenhuma queda eletrica e criada automaticamente a partir desses dados.

Para rollout do 0.4.1, aplicar as migrations 0002 e 0003 antes do deploy; manter compatibilidade com 0.3.x e 0.4.0. Validar em hardware apos OTA. A causa de reset e a estabilidade real ainda precisam de testes fisicos.

O contador registra todas as transicoes de boot observadas, inclusive varias no mesmo minuto; heartbeats consecutivos do mesmo boot nao incrementam o contador.
