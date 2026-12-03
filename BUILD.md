# Bygg- och testguide

## Windows med MSYS2 UCRT64

1. Installera MSYS2 från https://www.msys2.org/.
2. Öppna terminalen **MSYS2 UCRT64**.
3. Installera GCC:

   ```bash
   pacman -Syu
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc
   ```

4. Gå till katalogen där du packat upp projektet. Om den ligger på skrivbordet:

   ```bash
   cd /c/Users/$USERNAME/Desktop/factorizer-github
   ```

   Om sökvägen inte fungerar, byt `$USERNAME` mot ditt Windows-kontonamn.

5. Kompilera:

   ```bash
   g++ -O3 -march=native -std=c++17 -pthread factorizer.cpp -o factorizer.exe
   ```

6. Kontrollera att filen skapats och kör programmet:

   ```bash
   ls -lh factorizer.exe
   ./factorizer.exe
   ```

`-O3` aktiverar optimering, `-march=native` optimerar för processorn i den
aktuella datorn och `-pthread` aktiverar trådstödet. För en binär som ska kunna
flyttas till andra datorer kan du kompilera utan `-march=native`.

## Linux med GCC

```bash
g++ -O3 -std=c++17 -pthread factorizer.cpp -o factorizer
./factorizer
```

## Provkörning

Börja med en liten sökgräns:

```text
1000000
```

I testkörningen ska programmet hitta faktorn `13` och avsluta sökningen.
Detta är en enkel funktionskontroll, inte ett prestandatest.

Prova därefter större gränser, exempelvis:

- `100000000` – 100 miljoner
- `1000000000` – 1 miljard
- `10000000000` – 10 miljarder

Öka stegvis och följ minnesanvändning och körtid.

## Återuppta sökning

Starta programmet igen och ange exakt samma sökgräns. Då läser programmet
checkpoint-filen med motsvarande gräns. Färdiga segment hoppas över.

Checkpoint-filer skrivs i den katalog där programmet körs. Ta inte bort filen
om du vill behålla framstegen.
