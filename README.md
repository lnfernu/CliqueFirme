# Clique Firme | Mouse Double Click Fix & Pointer Stabilizer for Windows

**Free portable Windows x64 utility to reduce unwanted mouse double-clicks, accidental drag releases and small pointer jitter caused by worn or unstable mice.**

**Utilitário gratuito e portátil para Windows x64 que ajuda a corrigir cliques duplos involuntários, solturas durante o arraste e tremores do ponteiro do mouse.**

**1.7.0 Hotfix 1 experimental** · [Notas da versão](https://github.com/lnfernu/CliqueFirme/releases/tag/v1.7.0-hotfix1)

[![Download Clique Firme 1.7.0 Hotfix 1](https://img.shields.io/badge/Download-Clique%20Firme%201.7.0%20Hotfix%201-238636?style=for-the-badge&logo=windows)](./downloads/CliqueFirme-1.7.0-hotfix1-layout-Windows-x64.zip?raw=true)

[Português](#português) · [English](#english) · [Releases](https://github.com/lnfernu/CliqueFirme/releases) · [Código-fonte / Source code](./fonte)

**Atualização / Update:** motor de debounce reconstruído, monitoramento do hook, diagnóstico ao vivo e teste de cliques; Hotfix 1 corrige o espaço do diagnóstico. Preferências anteriores preservadas. / Rebuilt debounce engine, hook monitoring, live diagnostics and click test; Hotfix 1 fixes the diagnostic layout. Existing preferences are preserved.

[Relatório de testes / Test report](./RESULTADOS.txt) · [SHA-256](./downloads/CliqueFirme-1.7.0-hotfix1-layout-Windows-x64.zip.sha256)

## Português

### Seu mouse dá clique duplo sozinho ou o ponteiro fica tremendo?

O Clique Firme nasceu para ajudar a continuar usando um mouse com sinais de desgaste, sem precisar comprar outro imediatamente. Ele filtra eventos de entrada por software, sem alterar o DPI ou o driver do mouse.

| Problema | Recurso |
| --- | --- |
| Um clique vira dois | Filtro de cliques repetidos (debounce) |
| Botão direito dispara repetidamente | Filtro independente para o botão direito |
| Mouse solta arquivos durante o arraste | Proteção de arraste |
| Cursor tremendo ou pulando em pequenos movimentos | Estabilizador adaptativo do ponteiro |

### Download gratuito

**Versão 1.7.0 Hotfix 1 para Windows x64:** [Baixar ZIP](./downloads/CliqueFirme-1.7.0-hotfix1-layout-Windows-x64.zip?raw=true)

1. Encerre uma versão anterior, se estiver aberta.
2. Extraia o ZIP para uma pasta permanente.
3. Execute **ABRIR.cmd** ou **CliqueFirme.exe**.
4. Para corrigir cliques duplicados, ajuste o intervalo do botão desejado. Em uma instalação nova, o filtro esquerdo começa com 80 ms.
5. Para reduzir tremores, marque **Estabilizar o ponteiro**, comece com 2 pixels e clique em **Aplicar filtro**.

O X encerra o aplicativo. Ctrl+Alt+F11 também encerra pela bandeja quando o atalho está disponível. O painel pode ser recolhido na bandeja do Windows. A inicialização com o Windows é opcional e não exige administrador. Consulte o [guia completo de uso e compilação](./LEIA-ME.txt) para conhecer os ajustes.

### Perguntas frequentes

- **Resolve clique duplo involuntário?** O filtro pode reduzir cliques repetidos em intervalos curtos. Valores altos podem afetar duplos cliques intencionais.
- **Resolve mouse tremendo?** O estabilizador reduz pequenas oscilações alternadas do ponteiro. Saltos grandes do sensor podem continuar visíveis.
- **Corrige o defeito físico?** Não. O programa compensa sintomas por software; não repara componentes danificados.
- **É gratuito?** Sim, o download está disponível gratuitamente.

## English

### Does your mouse double-click on its own, jitter or release while dragging?

Clique Firme is a portable mouse utility for Windows x64. It helps compensate for common symptoms of worn mouse switches and unstable pointer movement without changing mouse DPI or drivers.

### Features

- Adjustable mouse debounce filter for unwanted double-clicks and mouse button chatter.
- Independent left and right button filtering.
- Drag protection against accidental button release.
- Adaptive pointer stabilization for small alternating movements (mouse jitter).
- System tray controls and optional startup with Windows.

### Free download and quick start

**[Download Clique Firme 1.7.0 Hotfix 1 for Windows x64](./downloads/CliqueFirme-1.7.0-hotfix1-layout-Windows-x64.zip?raw=true)**

1. Exit an older running version, if applicable.
2. Extract the ZIP to a permanent folder.
3. Run **ABRIR.cmd** or **CliqueFirme.exe**.
4. Set the click filtering interval for the affected button. Fresh installations start with a 80 ms left-button filter.
5. For pointer jitter, enable **Estabilizar o ponteiro** (stabilize pointer), start with 2 pixels, then select **Aplicar filtro** (apply filter).

The current interface and [full guide](./LEIA-ME.txt) are in Portuguese. The settings are adjustable, and startup with Windows is optional.

### Limitations

This software does not physically repair a broken mouse. Excessive debounce can suppress intentional clicks, and large sensor jumps may remain visible. Adjust settings to suit your mouse.

## Downloads, source and verification

- [Versão atual / Current download: 1.7.0 Hotfix 1](./downloads/CliqueFirme-1.7.0-hotfix1-layout-Windows-x64.zip?raw=true)
- [Windows x64 ZIP](./downloads/CliqueFirme-1.7.0-hotfix1-layout-Windows-x64.zip?raw=true)
- [Guide / Guia de uso e compilação](./LEIA-ME.txt)
- [Source code / Código-fonte](./fonte)

SHA-256 do ZIP / ZIP SHA-256:

```
a7b67570ba7b4d75a73047833ae431aac8f8df26ba713af3896bb6a5a588bc6f
```

Se o Clique Firme ajudar você, compartilhe o link com quem estiver enfrentando o mesmo problema. / If Clique Firme helps you, consider sharing the project with someone facing the same mouse problem.
