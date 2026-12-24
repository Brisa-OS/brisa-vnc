🇧🇷 Português · [🇺🇸 English](README.en.md)

# Brisa VNC

Dois apps de toque pequenos para o **[Brisa OS](https://github.com/Brisa-OS/brisa-os)**, um sistema Linux leve e feito
para o dedo para tablets antigos:

- **Brisa VNC** (`cliente/`): cliente VNC feito para o dedo (libvncclient + cairo), para ver e controlar outro
  computador pelo tablet.
- **Brisa VNC Servidor** (`compartilhar/`): mostra a tela do tablet para um computador com o x11vnc e uma **senha
  nova de 6 dígitos a cada vez**.

Os dois estão na loja do Brisa (receitas em `loja/`).

## Como se usa

**Brisa VNC (cliente)**

1. Digite o endereço (`host` ou `host:porta`; sem porta, 5900) e a senha. O olho mostra a senha; ela **nunca é
   gravada**. Os últimos endereços ficam numa lista (sem senha) para tocar e conectar.
2. Na sessão:

| Gesto / botão | O que faz |
|---|---|
| tocar | clique |
| segurar | botão direito |
| arrastar (em *Ajustar*) | arrastar com o botão apertado |
| arrastar (em *1:1*) | mover a vista |
| *Ajustar* / *1:1* | a tela remota inteira cabe / tamanho real |
| ▲ ▼ | roda do mouse |
| ⌨ | teclado na tela; as teclas vão para o computador remoto |

**Brisa VNC Servidor**

- *Ligar* sobe o x11vnc na tela do tablet (porta 5900) com uma senha nova, mostrada na tela; *só ver* impede o
  controle. O serviço continua ligado com o app fechado, até tocar em *Desligar* (a senha temporária é apagada).

## Conteúdo

| Pasta | O quê |
|---|---|
| `cliente/` | `vnc.c` + `Makefile` (cliente) |
| `compartilhar/` | `vnc-servidor.c` + `Makefile` (servidor) |
| `loja/` | receitas e ícones da loja do Brisa |

## Compilar

Dentro do `brisa-os`, os pacotes são compilados pelo Buildroot (`scripts/03-build-linux.sh`). Fora dele, num Linux
com X11, libvncclient e cairo, com o cabeçalho `estacao.h` do [brisa-base](https://github.com/Brisa-OS/brisa-base):

```bash
make -C cliente ESTACAO=<caminho do brisa-base>
make -C compartilhar ESTACAO=<caminho do brisa-base>
```

O servidor precisa do `x11vnc` instalado.

## Hardware

O Brisa OS foi feito e testado em **um aparelho específico**. Em outro hardware precisa de adaptação (DTS, U-Boot,
drivers e calibração do touch são deste tablet), mas a interface, a loja e os apps independem dele: veja
[quais tablets têm mais chance](https://github.com/Brisa-OS/brisa-os/blob/main/docs/15-compatibilidade.md) e
[como portar](https://github.com/Brisa-OS/brisa-os/blob/main/docs/16-portar-para-outra-placa.md).

| Item | Peça |
|---|---|
| Tablet | **Ainol Novo 7 Rainbow** (7"), placa-mãe genérica **SC3076N_V02** (revisão V02, 2012; usada por várias marcas) |
| SoC | **Allwinner A13** (sun5i): 1 núcleo **ARM Cortex-A8** a 1 GHz, GPU **Mali-400 MP1** (Mesa/lima) |
| PMIC | X-Powers **AXP209** |
| RAM | **512 MB** DDR3 (2× SK Hynix H5TQ2G83EFR, barramento de 16 bits) |
| Armazenamento | NAND **Hynix H27UBG8T2BTR** de 4 GB (MLC, usada em modo SLC = ~2 GB) + microSD |
| Tela | LCD RGB de 7", **800×480**, backlight de LEDs |
| Touch | capacitivo, sensor LT70020A1 com controlador **Silead GSL1680** (I2C) |
| Wi-Fi | **Realtek RTL8188EUS** (USB, 802.11n; trocado pelo autor, driver `rtl8xxxu`). Original: MediaTek MT7601U |
| Bateria | 3,7 V, 2300 mAh |
| Botões | Liga, Volume −/+, Home (LRADC) |
| Conectores | micro-USB OTG (também usado no modo FEL para gravação), microSD, carregador DC, fone |

Detalhes, fotos da placa e o diário da engenharia reversa: [`docs/01-hardware.md`](https://github.com/Brisa-OS/brisa-os/blob/main/docs/01-hardware.md).

## Autores

Criado em parceria por **Alan Grossi** e **Claude** (Anthropic), em 2026: o Alan define o produto, monta e testa o
hardware e aprova cada versão; o Claude, pelo Claude Code, escreve o código, os scripts de build e a documentação.
Os commits levam os dois nomes.

## Licença

GPL-3.0 ou posterior.
