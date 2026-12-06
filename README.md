# Vox Choir (harmonizador de voz) - VST3

Pega a sua voz cantando uma melodia e cria de 1 a 6 vozes de harmonia
dentro da tonalidade e escala que voce escolher.

## Como gerar o .vst3 (sem instalar nada)
1. Crie um repositorio gratuito no GitHub e suba todo o conteudo desta pasta
   (inclusive a pasta oculta `.github`).
2. Abra a aba **Actions**, escolha **Build VST3 (Windows)** e espere terminar (uns 10-15 min na primeira vez).
3. Dentro da execucao, baixe o artefato **VoxChoir-VST3** (um .zip).
4. Extraia e copie a pasta `Vox Choir.vst3` para `C:\Program Files\Common Files\VST3`.
5. No FL Studio: Options > Manage plugins > **Find installed plugins**.
   (Precisa de FL Studio com suporte a VST3, versao 20.8 ou mais nova.)

## Como usar
- Coloque o plugin numa faixa de **voz solo** (uma nota por vez, sem reverb pesado).
- Defina **Tonalidade** e **Escala** da musica.
- Cada uma das 6 vozes tem: **Intervalo** (em graus da escala), **Volume** e **Pan**.
  Intervalo "Off" desliga a voz.
- **Humanizacao**: pequenas variacoes de afinacao e de tempo entre as vozes (efeito de varias pessoas).
- **Voz original / Coral**: mistura entre a voz seca e as harmonias.

## Limitacoes desta primeira versao
- Latencia de ~40 ms (o FL Studio compensa sozinho na mixagem).
- Funciona com voz monofonica; reverb ou eco muito forte na entrada atrapalha a deteccao.
- Interface e a generica do JUCE (lista de controles). Visual personalizado vem depois de validarmos o som.
- Grave a voz limpa (seca) e coloque o efeito depois, para o melhor resultado.
