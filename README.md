# Klangbild Orgel

Zugriegel-Orgel mit Leslie: das erste **Instrument** der Klangbild-Reihe, gespielt über MIDI.
Audio Unit für Logic Pro (außerdem VST3 und Standalone), gebaut mit [JUCE](https://juce.com).

![Klangbild Orgel](docs/screenshot.png)

In Logic: **Software-Instrument-Spur** anlegen → Instrument-Slot → *AU-Instrumente → Klangbild → KB Orgel*.

## Bedienung

| Element | Wirkung |
|---|---|
| **Zugriegel** | neun Riegel von 16' bis 1'. Nach unten ziehen = lauter, wie beim Original |
| **Röhre** | Vorverstärker von sauber bis knurrend |
| **Leslie** | Aus, Stopp, Langsam, Schnell – Horn und Trommel laufen unterschiedlich träge hoch |
| **Percussion** | Oktave oder Quinte, kurz oder lang. Klingt nur, wenn vorher keine Taste lag |
| **Vibrato / Chorus** | V1–V3 und C1–C3 |
| **Klick** | Tastenklick, weich ↔ knackig |
| **Trommel / Horn, Breite, Hochlauf** | Balance, Mikrofonabstand und Trägheit des Leslie |
| **Raum** | kurzer Raumklang |
| **Schweller** | Lautstärkepedal vor der Röhre: leiser heißt auch sauberer |
| **Haltepedal** | *schaltet Leslie* (jeder Tritt wechselt langsam/schnell) oder *hält Töne* |

**Über MIDI:** Haltepedal (CC 64) und Modulationsrad (CC 1) schalten das Leslie, das Expression-Pedal (CC 11) ist der Schweller.
Bei gezogener Percussion schweigt der 1'-Riegel – das ist beim Original genauso.

Nachgebildet sind 91 frei laufende Tonräder mit den echten Zahnrad-Übersetzungen, versetzt schließende Tastenkontakte und leichtes Übersprechen.

### Presets
Jazz · Soul · Blues-Shuffle · Gospel · Ballade · Kirche · Rock · Funk · Pfeifend · Mellow · Reggae · Solo

## Installation in Logic Pro

Am einfachsten über den [Klangbild-Installer](https://github.com/Guitoli1/KlangbildInstaller):

```bash
curl -fsSL https://raw.githubusercontent.com/Guitoli1/KlangbildInstaller/main/install.sh | bash
```

## Selbst bauen

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
