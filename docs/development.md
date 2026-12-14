# Desenvolvimento

[Documentação](README.md)

## Ambiente Python com uv

O projeto usa Python 3.11+ e [uv](https://docs.astral.sh/uv/). O uv acelera principalmente a resolução, instalação e reutilização do cache de dependências; não torna o código Python em execução mais rápido.

As versões dos formatadores e do pyserial estão definidas em pyproject.toml e resolvidas no uv.lock. Não é necessário criar um venv ou instalar requirements manualmente.

```sh
uv sync --locked
uv run --locked uv run --locked python tools/quality.py --fix
uv run --locked uv run --locked python tools/quality.py
uv run --locked python -m unittest discover -s tests -v
```

O mesmo comando funciona no Windows e Linux. A pasta .venv é local e ignorada. Para testes que reiniciam o ESP pela serial, inclua o grupo opcional hardware:

```sh
uv sync --locked --group hardware
uv run --locked --group hardware python tools/hardware_integration.py --help
```

Para atualizar dependências deliberadamente, edite pyproject.toml e execute uv lock; revise o lockfile antes de commitar. O CI usa --locked para impedir mudanças implícitas.

## Formatação e lint

| Linguagem | Formatação | Lint |
| --- | --- | --- |
| C/C++/Arduino | clang-format 19.1.7 | cpplint 2.0.0 |
| Python | Ruff 0.11.13 | Ruff 0.11.13 |

O clang-format exige linhas em branco entre definições e antes de modificadores de acesso, além de limitar linhas vazias consecutivas. Os grupos de includes são preservados. Uma regra adicional em tools/quality.py separa blocos internos de controle adjacentes, sem alterar else/catch/do-while. Os testes verificam a rejeição e correção automática de espaçamento ausente. O runner atua apenas em fontes rastreadas pelo Git. Não modifica credenciais, chaves, dependências ou binários. --fix aplica formatação e correções seguras; sem argumentos apenas verifica. O lint C/C++ é de estilo, não substitui a compilação e análise estática.

## Cobertura automatizada

Execute `uv run --locked python tools/coverage_check.py` com G++ e gcov no PATH. O CI exige cobertura mínima e publica os relatórios. Veja [cobertura de testes](coverage.md) para limites, escopo e cenários.

## Testes C++

Linux/WSL (G++ instalado):

```sh
for test in tests/*_test.cpp; do
  g++ -std=c++11 -Wall -Wextra -Werror -I tests/fakes "$test" -o /tmp/home-agent-test && /tmp/home-agent-test || exit 1
done
```

Windows (PowerShell, G++ no PATH):

```powershell
foreach ($test in Get-ChildItem tests -Filter '*_test.cpp') {
  $out = Join-Path $env:TEMP 'home-agent-test.exe'
  g++ -std=c++11 -Wall -Wextra -Werror -I tests/fakes $test.FullName -o $out
  if ($LASTEXITCODE -ne 0) { throw "Compilation failed" }
  & $out
  if ($LASTEXITCODE -ne 0) { throw "Test failed" }
}
```

O teste de assinatura Python requer OpenSSL no PATH (Git for Windows também fornece o executável).

## Firmware e integração

A compilação está descrita em [instalação](getting-started.md). Teste rápido sem desligar o PC:

```sh
uv run --locked python tools/hardware_check.py IP_ESP --wake
```

Para a integração completa, use o ESP conectado via USB e o binário específico do dispositivo:

```sh
uv run --locked --group hardware python tools/hardware_integration.py IP_ESP --serial-port COM4 --wake --unsigned build/home_agent.ino.bin --signed build/home-agent-signed.bin --install --leave-mode auto
```

Esse teste reinicia o ESP e altera temporariamente configurações, valida a OTA e restaura o alvo. Em caso de falha tenta retornar ao modo manual e restaurar a configuração inicial. Não execute sem acesso físico de recuperação. O teste não desliga o PC.

## CI e critérios de aceite

O workflow do GitHub Actions verifica qualidade, executa testes de host e compila o firmware com e sem suporte OTA, usando as versões fixadas. Os jobs hospedados de qualidade, host e firmware passaram no PR #3. As evidências locais e a cobertura instrumentada são registradas separadamente.

Consulte [checklist físico](acceptance.md) e [relatório da versão](review-0.3.0.md).

## Layout do firmware

Os arquivos de implementação ficam em `firmware/home_agent/src/`, agrupados por responsabilidade. O Arduino CLI compila recursivamente essa pasta; mantenha o sketch de entrada e os headers de configuração locais na raiz do sketch. Atualize o inventário de cobertura em `tools/coverage_check.py` ao adicionar ou mover código C/C++. Veja [arquitetura](architecture.md).
