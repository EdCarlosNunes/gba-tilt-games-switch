<div align="center">
  <img src="icon.jpg" alt="Game Boy Advance - Tilt Games" width="180" />
  <h1>Game Boy Advance — Nintendo Classics (Nintendo Switch)</h1>
  <p>
    <strong>Emulador de Game Boy Advance para Nintendo Switch (CFW / Atmosphère)</strong><br/>
    Desenvolvido para o canal <a href="https://www.youtube.com/channel/UCFceh7_DVDC0DYkPaKW7ClA" target="_blank"><strong>Tilt Games</strong></a> no YouTube!
  </p>
</div>

---

> [!IMPORTANT]
> **AVISO LEGAL:** Este software é **apenas um emulador** (baseado no núcleo open-source `libmgba`). **Nenhum jogo (ROM) ou arquivo da Nintendo acompanha este projeto.** Você deve utilizar apenas cópias de backup dos seus próprios jogos originais em formato `.gba` ou `.zip`, colocando-os na pasta `roms/` do seu cartão SD.

---

## ✨ O que há de novo e Recursos

- **Interface Estilo Nintendo Switch Online (NSO):**
  - Barra lateral vermelha clássica com **foto real do seu perfil do Switch**;
  - Grade de capas 5 colunas com a **lombada oficial prata 3D do Game Boy Advance** sem cortar nenhuma arte;
  - **Troca de Usuário do Switch:** clique na foto do perfil para alternar entre contas do Switch — cada usuário tem seus próprios **saves, save states, favoritos e troféus** separados!
- **Detecção Automática de ROMs:**
  - Basta colocar seus arquivos `.gba` ou `.zip` na pasta `sdmc:/switch/gba-nso/roms/` (ou `sdmc:/ROMs/`) e o app reconhece todos os jogos automaticamente ao abrir. Também é possível escolher qualquer pasta pelo botão **`X`**.
- **Capas Automáticas + Busca Manual:**
  - Baixa capas automaticamente pelo Wi-Fi (ou pelo PC usando `tools/baixar_capas.bat`);
  - Caso algum jogo fique sem capa, aperte **`R`** em cima dele para buscar e escolher manualmente no **SteamGridDB**!
- **Filtro CRT Leve + 5 Molduras de GBA:**
  - **Filtro CRT Leve (TV de Tubo)** ativado por padrão a **60 FPS** cravados (com opções *Original*, *Pixel Perfect* e *LCD Grid*);
  - **7 opções de moldura** no menu de pausa (**`ZL + ZR`**): *NSO Clássica*, *GBA Azul*, *GBA Roxo*, *GBA Verde*, *GBA Vermelho*, *GBA Amarelo* e *Sem Moldura* — com a tela do jogo encaixada na proporção exata **3:2** sem cortar nada!
- **Sistema de Troféus Offline com Pop-up estilo PS5:**
  - Funciona **100% offline** (sem precisar de internet nem API) para qualquer jogo de GBA!
  - **12 troféus por jogo** (Bronze, Prata, Ouro e Platina) com pop-up animado estilo PlayStation 5 na tela, contagem abaixo da foto do usuário e lista detalhada de conquistas ao clicar em cada jogo.
  - **Ativar / Desativar Notificações:** dentro da aba **Conquistas & Troféus**, aperte **`X`** para ligar ou desligar o pop-up na tela (os troféus continuam sendo contabilizados normalmente mesmo com o pop-up desligado).

---

## 📸 Capturas de Tela (Rodando no Nintendo Switch)

### 1. Tela Principal (Visual NSO + Lombada GBA + Perfil & Troféus)
Grade de capas com a lombada prata 3D do Game Boy Advance em todos os jogos, foto real do usuário do Switch no canto superior esquerdo e placar de pontos e troféus logo abaixo.  
![Tela Principal](docs/screenshots/01_menu_principal.jpg)

### 2. Sistema de Favoritos (Estrela Dourada)
Marque seus jogos preferidos com **`Y`** para exibir a estrela dourada no canto da capa e filtre rapidamente pelo ícone de estrela na barra lateral.  
![Favoritos](docs/screenshots/02_favoritos.jpg)

### 3. Molduras de GBA + Filtro CRT Leve (TV de Tubo)
Jogue com o filtro CRT leve a 60 FPS e escolha entre 5 molduras coloridas de GBA (Azul, Roxo, Verde, Vermelho, Amarelo), NSO Clássica ou Sem Moldura — com a tela encaixada na proporção exata 3:2.  
![Moldura GBA e Filtro CRT](docs/screenshots/03_moldura_gba_crt.jpg)

### 4. Notificação Pop-up de Troféus (Estilo PlayStation 5)
Desbloqueie troféus **100% offline** durante o jogo com pop-up animado no canto superior direito mostrando o troféu em pixel art, título, descrição e pontuação.  
![Pop-up de Troféu](docs/screenshots/04_popup_trofeu.jpg)

### 5. Menu de Suspensão (`ZL + ZR`)
Salve e carregue Pontos de Suspensão (Save States), troque o filtro de tela e alterne a moldura do GBA a qualquer momento sem sair do jogo.  
![Menu de Suspensão](docs/screenshots/05_menu_suspensao.jpg)

### 6. Aba de Conquistas & Troféus (Progresso por Jogo)
Veja seu total de pontos, contagem de troféus (Platina, Ouro, Prata e Bronze) e a lista de jogos com capa, quantidade desbloqueada e porcentagem.  
![Lista de Conquistas](docs/screenshots/06_lista_conquistas.jpg)

### 7. Detalhes dos Troféus do Jogo
Ao clicar (`A`) em qualquer jogo na aba de Conquistas, veja todos os troféus já **`[DESBLOQUEADO]`** e **`[BLOQUEADO]`**, com o objetivo de cada um.  
![Detalhes dos Troféus](docs/screenshots/07_detalhes_trofeus.jpg)

---

## 🎮 Controles

| Botão no Switch | No Menu Principal | Durante o Jogo |
|---|---|---|
| **A (Direita)** | Abrir jogo / Confirmar | Botão A do GBA |
| **B (Baixo)** | Voltar / Cancelar | Botão B do GBA |
| **X (Cima)** | Escolher pasta de ROMs | Botão A do GBA |
| **Y (Esquerda)** | Favoritar jogo (Estrela) | Botão B do GBA |
| **R** | Buscar capa manual (SteamGridDB) | Botão R do GBA |
| **ZL + ZR** | — | **Menu de Suspensão** (Save/Load State, Filtros, Molduras) |

---

## 📥 Como Instalar no Nintendo Switch

1. Baixe o arquivo **`gba-nso.nro`** na aba [Releases](../../releases).
2. Copie para o cartão SD do seu Switch em:
   ```text
   sdmc:/switch/gba-nso/gba-nso.nro
   ```
3. Crie a pasta de jogos e coloque suas próprias ROMs (`.gba` ou `.zip`) em:
   ```text
   sdmc:/switch/gba-nso/roms/
   ```
4. Abra o aplicativo pelo **Homebrew Menu** (dica: segure `R` ao abrir um jogo para liberar toda a RAM).

---

## 📺 Canal Tilt Games

Acompanhe tutoriais, novidades e outros projetos no YouTube:  
👉 **[youtube.com/channel/UCFceh7_DVDC0DYkPaKW7ClA](https://www.youtube.com/channel/UCFceh7_DVDC0DYkPaKW7ClA)**
