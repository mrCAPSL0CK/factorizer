# Factorizer

Ett flertrådat C++-program som söker efter primtalsfaktorer till

`N = 10^(100^100) - 3`

Programmet använder segmenterad sållning för att generera primtalskandidater,
ett restklassfilter för att minska antalet tester och modulär exponentiering
för att testa delbarhet. Kandidater verifieras med deterministisk
Miller–Rabin för 64-bitars heltal.

## Funktioner

- Inställningsbar sökgräns vid programstart.
- Flertrådad sökning baserad på tillgänglig hårdvara.
- Segmenterad sållning med 1 000 000 udda tal per segment.
- Statusrapport var 15:e sekund.
- Checkpoint-filer separerade per sökgräns.
- Kan återuppta färdiga segment från en tidigare körning.

## Snabbstart på Windows (MSYS2 UCRT64)

Installera GCC i MSYS2 UCRT64:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc
```

Kompilera:

```bash
g++ -O3 -march=native -std=c++17 -pthread factorizer.cpp -o factorizer.exe
```

Kör:

```bash
./factorizer.exe
```

Programmet frågar efter högsta faktorn som ska undersökas. Ange endast siffror,
till exempel `1000000000` för en miljard.

Se [BUILD.md](BUILD.md) för fler instruktioner och testexempel.

## Sökgräns och resursbehov

Tillåtna värden är 7 till 1 000 000 000 000 (1 biljon). Den övre gränsen är
programmets konfigurerade säkerhetsgräns; den innebär inte att en sökning upp
till den gränsen är snabb eller praktiskt genomförbar. Programmet behöver
förbereda basprimtal upp till ungefär kvadratroten av sökgränsen. Minnesbehov
och körtid ökar därför med sökgränsen.

## Checkpoints

En separat fil skapas för varje sökgräns, exempelvis:

- `factorizer_checkpoint_1000000000.txt`
- `factorizer_checkpoint_50000000000.txt`

Behåll checkpoint-filen i programmets aktuella arbetskatalog för att kunna
återuppta sökningen. Checkpoint sparas vid statusrapportering och när sökningen
avslutas. Ett abrupt strömavbrott kan göra att arbete sedan senaste sparningen
måste göras om.

## Viktig matematisk tolkning

Programmet söker endast efter faktorer upp till den angivna sökgränsen. Att en
körning avslutas utan fler faktorer betyder inte att talet saknar större
faktorer eller att fullständig faktorisering har uppnåtts.

Det modulära testet använder Fermats lilla sats för primtalskandidater. Därför
är det viktigt att kandidaterna verkligen är primtal; programmet genererar dem
med sållning och verifierar varje faktor som hittas.

## Begränsningar

- Kräver en kompilator som stöder `unsigned __int128` (exempelvis GCC eller
  Clang). Microsofts vanliga MSVC-kompilator stöder inte denna typ direkt.
- Checkpoint-formatet är versionsmärkt. Äldre checkpoint-filer från andra
  versioner ignoreras av den här versionen.
- Programmet är ett experimentellt sökverktyg, inte ett formellt certifikat
  för fullständig faktorisering.

## Licens

MIT. Se [LICENSE](LICENSE).
