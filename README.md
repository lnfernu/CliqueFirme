# Clique Firme 2.0.1 — Precision Fusion

Utilitário portátil para Windows x64, escrito em C nativo, que filtra cliques repetidos indesejados e estabiliza o ponteiro de mouses com sinais de desgaste.

## Download

[Baixar a versão atual nas Releases](https://github.com/lnfernu/CliqueFirme/releases/tag/v2.0.1).

Extraia o ZIP inteiro, encerre a versão anterior pela bandeja e execute `ABRIR.cmd`. Confirme a solicitação normal de administrador do Windows. Não precisa de Python, instalador ou compilação.

## Recursos

- Filtros independentes por botão, proteção de arraste e recuperação de falhas de soltura.
- Cinco perfis de estabilização, incluindo Precision Fusion, com ajuste de raio e calibração individual opcional.
- Diagnóstico dos cliques e movimentos, teste local, contadores e exportação manual de log.
- Configurações anteriores compatíveis, monitoramento do hook, tema e inicialização automática opcional.
- O X, Alt+F4 e minimizar ocultam a janela sem interromper o filtro quando o ícone da bandeja está disponível. Clique no ícone para reabrir; botão direito → Sair encerra normalmente. Ctrl+Alt+F11 permanece como saída de emergência.
- A execução do filtro exige elevação normal via UAC. Se usar a inicialização automática, reconfigure a opção na nova pasta. Ao entrar no Windows, a autorização será solicitada; negar impede o início do filtro.

## Calibrar

Selecione Precision Fusion, marque Estabilizar o ponteiro e aplique. Use Calibrar: mantenha o mouse parado na fase de repouso (2 s de preparo + 8 s); depois, faça movimentos finos voluntários na segunda fase (2 s de preparo + 8 s). O filtro de cliques e arraste continua durante a calibração. Se houver sugestão de raio, avalie-a e aplique manualmente. Compare os perfis nas mesmas condições e mantenha o que funciona melhor para seu mouse.

## Limites e validação

O programa não aumenta DPI físico, polling USB nem reconstrói informação perdida pelo sensor. A calibração é uma heurística e pode confundir ruído e movimento intencional; não há garantia de compatibilidade universal. A temporização de callbacks não é uma medição da latência do hardware.

A compilação cruzada x64 e dez suítes portáteis C passaram na entrega 2.0.1. O usuário relatou melhora perceptível em uso real. Não houve validação formal independente no Windows de UAC, bandeja, login, latência ou compatibilidade geral. Consulte [RESULTADOS-2.0.1.txt](RESULTADOS-2.0.1.txt).

## Código e testes

`fonte/` contém o código nativo e os recursos; `testes/` tem as suítes de regressão, inclusive referência comparativa do algoritmo. `COMPILAR.cmd` usa MinGW-w64 x64; `TESTAR.cmd` executa as suítes. Os EXEs atuais estão em `build/`. O histórico anterior permanece no Git e nas releases existentes.
