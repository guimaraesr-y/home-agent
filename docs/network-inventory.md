# Inventário da rede (0.5.0)

A descoberta automática não se limita aos alvos do monitoramento. O ESP percorre todos os endereços de host da LAN IPv4 privada diretamente conectada, conforme endereço e máscara recebidos. Suporta redes /22 a /30; redes maiores ou não privadas são indicadas como não suportadas, sem truncamento silencioso. Não há sondagem de redes públicas, segmentos roteados ou portas de serviços. Uma sondagem ICMP por segundo, timeout 150 ms, sem sondagem durante OTA ou sob limite de heap. MAC obtido pelo cache ARP do próprio SDK. Uma resposta ICMP e um registro ARP são evidências distintas; cache ARP, proxy ARP, IP reutilizado e isolamento de clientes podem afetar o resultado. Ausência de resposta não prova desconexão.

Até seis observações aguardam o heartbeat HTTPS já existente; após sucesso libera o lote. Se cheio, pausa a descoberta; se a rede muda ou desconecta, descarta lote antigo. Payload limitado a 2048 bytes. Não guarda toda a lista em RAM. Primeira coleta de uma LAN /24 leva pelo menos ~4 min, podendo demorar mais por backpressure, falhas de rede e demais serviços. D1 mantém registros por rede/IP/MAC, com primeira/última observação, última resposta, tipo de evidência e nome definido pelo usuário. O painel exibe IP, MAC, prefixo, tipo de MAC, função conhecida pelo endereço, datas e filtros; não inventa sistema operacional, fabricante ou nome.

## Rede inteira, inclusive outros segmentos

A lista automática representa o que o ESP realmente consegue observar. Clientes isolados, VLANs, rede de convidados, outros roteadores, dispositivos IPv6-only ou adormecidos podem não aparecer. Para complementar, o painel aceita importação manual de registros obtidos no roteador, em JSON de até 30 registros por vez, com IP, MAC e campos opcionais name, vendor, connection e segment. Esses registros são separados e datados, não garantem presença atual. Ainda não existe coleta autenticada automática do roteador; requer API/exportação compatível. Não há tentativa de acesso a credenciais, varredura entre segmentos ou inferência de fabricante por prefixo sem registro confiável.

## Privacidade e operação

Migration 0004 é aditiva. Inventário separado da telemetria normal e histórico de eventos; GET /api/inventory e alterações exigem sessão do painel, mutações exigem mesma origem. Dados não enviados a serviços externos de identificação. Retenção de consultas de 30 dias; limpeza periódica dos registros LAN durante heartbeat e de importados durante importação. Exibição limitada a 1024 registros por fonte, com indicação de truncamento. Aliases são específicos de rede/IP/MAC; mudanças de IP podem criar nova entrada. Não confundir endereço do PC com identidade verificada pelo monitor WoL.

Implantação: revisar PRs anteriores, aplicar migrations 0002–0004, deploy Worker, OTA assinada e teste de hardware. Medir heap/TLS, tempo de descoberta, comparar com lista real do roteador e confirmar que a recuperação local segue funcionando. Nenhuma varredura real ou atualização física realizada neste ciclo.

A importacao aceita ate 30 registros, com limite de corpo exclusivo de 64 KiB; os demais endpoints mantem 4 KiB. A interface envelhece as evidencias localmente e invalida indicadores recentes quando perde comunicacao.
