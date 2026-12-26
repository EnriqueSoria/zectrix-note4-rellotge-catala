# Rellotge català per a Zectrix NOTE4

**1.8.10-local.1** · NOTE4 monocrom N16R8 · SSD2683 · 400 × 300

Mostra l’hora en català, la data i l’hora digital. Cada minut es desperta, actualitza tota la pantalla i torna a dormir. S’ha comprovat en un NOTE4 físic que l’hora avança amb Terminus aturat.

El PCF8563 desa l’hora en UTC. El rellotge aplica l’horari d’estiu i d’hivern de Madrid. Fa servir la Wi-Fi desada per sincronitzar-se per NTP a l’inici i cada dia. Si perd l’alimentació i no conserva una hora vàlida, cal tornar a sincronitzar-lo. L’autonomia amb bateria encara no s’ha mesurat.

## Compilació a Linux

Calen Git, Python 3 amb venv i un compilador C++17. Des de l’arrel del repositori:

```sh
python3 -m venv .venv
.venv/bin/pip install platformio==6.1.19
./prepare.sh
.venv/bin/pio run -d firmware -e zectrix_note4_clock
```

El codi propi és a include, src, test i tools. El guió crea el directori firmware a partir de [TRMNL zectrix, revisió 76f89b0](https://github.com/LitoMore/trmnl-firmware/tree/76f89b09dec420c73a970a7c5bb2fcc61009eba1), hi aplica integration.patch i hi copia els fitxers del rellotge. Per repetir el procés, conserva o mou primer el directori generat.

## Proves locals

```sh
g++ -std=c++17 -Wall -Wextra -Werror -Iinclude test/local_clock_host.cpp -o clock-test
./clock-test preview.bmp
```

Comprova la composició dels 1.440 minuts, el calendari del PCF8563, els canvis d’hora i el temps de son.

## Ús i seguretat

- OK demana una sincronització. Mantén AMUNT durant el reinici per alternar entre el rellotge i TRMNL. El mode queda desat. Per configurar la Wi-Fi, utilitza el portal de TRMNL i torna al mode rellotge.
- Evita mantenir BOOT/OK durant el reinici perquè pot activar el mode de descàrrega.
- La compilació no escriu al dispositiu. Abans d’instal·lar, verifica el model, fes una còpia completa de la memòria flaix i comprova les particions i l’aplicació activa. El binari d’aplicació no és una imatge de recuperació. Incompatible amb NOTE4C.

Vegeu LICENSE i [la llicència de la font DejaVu](docs/clock-font-license.txt).
