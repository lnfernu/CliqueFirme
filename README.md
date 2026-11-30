# Clique Firme | Mouse Double Click Fix & Pointer Stabilizer for Windows

**Free portable Windows x64 utility to reduce unwanted mouse double-clicks, accidental drag releases and small pointer jitter caused by worn or unstable mice.**

**Utilitário gratuito e portátil para Windows x64 que ajuda a corrigir cliques duplos involuntários, solturas durante o arraste e tremores do ponteiro do mouse.**

**1.6.2 experimental** · [Baixar pacote original com fontes e executável de teste x64](./downloads/CliqueFirme-1.6.2-fonte.zip?raw=true). Validação em uma sessão real do Windows pendente.

[![Download Clique Firme 1.6](https://img.shields.io/badge/Download-Clique%20Firme%201.6-238636?style=for-the-badge&logo=windows)](./downloads/CliqueFirme-1.6-Windows-x64.zip?raw=true)

[Português](#português) · [English](#english) · [Releases](https://github.com/lnfernu/CliqueFirme/releases) · [Código-fonte / Source code](./fonte)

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

**Versão 1.6 para Windows x64:** [Baixar ZIP](./downloads/CliqueFirme-1.6-Windows-x64.zip?raw=true)

1. Encerre uma versão anterior, se estiver aberta.
2. Extraia o ZIP para uma pasta permanente.
3. Execute **ABRIR.cmd** ou **CliqueFirme.exe**.
4. Para corrigir cliques duplicados, ajuste o intervalo do botão desejado. Em uma instalação nova, o filtro esquerdo começa com 35 ms.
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

**[Download Clique Firme 1.6 for Windows x64](./downloads/CliqueFirme-1.6-Windows-x64.zip?raw=true)**

1. Exit an older running version, if applicable.
2. Extract the ZIP to a permanent folder.
3. Run **ABRIR.cmd** or **CliqueFirme.exe**.
4. Set the click filtering interval for the affected button. Fresh installations start with a 35 ms left-button filter.
5. For pointer jitter, enable **Estabilizar o ponteiro** (stabilize pointer), start with 2 pixels, then select **Aplicar filtro** (apply filter).

The current interface and [full guide](./LEIA-ME.txt) are in Portuguese. The settings are adjustable, and startup with Windows is optional.

### Limitations

This software does not physically repair a broken mouse. Excessive debounce can suppress intentional clicks, and large sensor jumps may remain visible. Adjust settings to suit your mouse.

## Downloads, source and verification

- [Download anterior / Previous download: 1.6](./downloads/CliqueFirme-1.6-Windows-x64.zip?raw=true)
- [Windows x64 ZIP](./downloads/CliqueFirme-1.6-Windows-x64.zip?raw=true)
- [Guide / Guia de uso e compilação](./LEIA-ME.txt)
- [Source code / Código-fonte](./fonte)

SHA-256 do ZIP / ZIP SHA-256:

```
6337eff8e4ae8199d443ae3180b23a1b000b72b9188f198cc6d545dff294bda0
```

Se o Clique Firme ajudar você, compartilhe o link com quem estiver enfrentando o mesmo problema. / If Clique Firme helps you, consider sharing the project with someone facing the same mouse problem.
