<div align="center">

<img src="assets/logo.png" width="140" alt="ValEngine">

# ValEngine BR

Treino de mira, pre-aim e ritmo com o jeito, as armas e os mapas do VALORANT.

**[Baixar o instalador](https://github.com/clayprod/ValEngine-BR/releases/latest/download/ValEngine-BR-Instalador.exe)**

<img src="assets/screenshot.jpg" width="900" alt="Jett na Ascent">

</div>

É uma versão modificada do [ValEngine, de koalabrezo](https://github.com/koalabrezo/ValEngine), que fez o motor e quase tudo que está aqui.
Projeto de fã, sem ligação com a Riot Games. O VALORANT e tudo que é lido dele pertencem à Riot Games.

## Instalar

Precisa de Windows 10 ou 11 de 64 bits, do VALORANT instalado e de cerca de 10 GB livres.

1. Feche o VALORANT.
2. Baixe e abra o instalador. Ele não é assinado, então o Windows pode avisar: "Mais informações" e "Executar assim mesmo".
3. Abra o ValEngine BR. Na primeira vez ele lê os mapas, as armas e os sons do seu VALORANT, o que leva alguns minutos.

Use sempre com o VALORANT fechado. O ValEngine não abre nem altera o jogo, mas a Riot não dá nenhuma garantia sobre programas como este.

## Atualizar

Quando sai versão nova, o menu mostra o botão **Update**. Configurações, drills, músicas e skins escolhidas continuam como estão.

Depois de um patch do VALORANT, se aparecer que os arquivos não puderam ser lidos, baixe o instalador de novo e instale na mesma pasta.

## O que esta versão tem a mais

- 470 drills em 13 mapas: pre-aim, off angles, cantos, regiões, retake e mira
- aba **Segurar ângulo** em todos os mapas: 12 posições por mapa, com bots abrindo de lado sem parar
- bots parados nos drills de pre-aim, e sorteio das posições pela frequência com que são usadas
- modo Arena, com bots que andam, pulam, agacham e renascem
- MSAA, filtro anisotrópico e raio-x (tecla H)
- Rhythm com pontuação no estilo do osu!, cinco níveis por música e importação direta de mapas do osu!
- 96 treinos prontos da Ascent em sequência (Play, Drills), bots Radiant mais naturais e novos fundos do Skins Range, de luucabg
- troca de arma pela roda do mouse, de Axikop
- correções de mxziino, clock e cyruswastaken: zonas de queda inclinadas, intervalo entre bots na defesa, abrir direto num drill com `--drill`
- a mesma tecla para interagir e defusar, e importação de qualquer código de mira

## Músicas do Rhythm

Nenhuma música vem junto, porque são obras de outros artistas. Baixe um mapa no site do osu! (arquivo `.osz`) e, no Rhythm, use **IMPORT FROM OSU!**, ou solte o arquivo em `beatmaps`, na pasta da instalação. Saem cinco níveis, de easy a extreme.

A arma tem o recuo e a dispersão do jogo. Para tiro sempre na mira, desligue *Recoil and Spread* nas opções do modo.

No menu também dá para criar uma a partir de qualquer MP4, ou copiar pastas de músicas para `beatmaps`, na pasta da instalação.

## Publicar uma versão

1. Suba o número em `VERSION` (o último é sempre maior que o anterior) e faça o commit.
2. `git tag v1.24.03` e `git push origin main v1.24.03`. O GitHub compila, testa, monta o instalador e publica.

Num patch do VALORANT, troque antes o segredo `VAL_AES_KEY` e a variável `VAL_GAME` (por exemplo `13.11`) em Settings, Secrets and variables, Actions.

O código é explicado em [Architecture](docs/ARCHITECTURE.md) e [Testing](docs/TESTING.md).

## Licença

[GNU GPL 3.0](LICENSE), como o original. O que é usado de outros está em [THIRD_PARTY.md](THIRD_PARTY.md).
