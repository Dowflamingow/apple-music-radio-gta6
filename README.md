# Apple Music Radio pour GTA VI (non officiel)

*English below.*

Un mod [VISE](https://github.com/letilav0/VISE) qui ajoute une station **APPLE MUSIC** à la roue des radios. En voiture, sur cette station, c'est ta musique Apple Music (l'appli Windows) qui joue. Une appli dans le téléphone du jeu permet de choisir une playlist, de passer les morceaux et de régler le volume.

> Projet de fan, non officiel. Il n'est ni affilié à, ni approuvé par Apple, Rockstar Games ou Take-Two. « Apple Music » est une marque d'Apple Inc.

## Fonctions

- Station **APPLE MUSIC** dans la roue des radios. Elle prend la place de **WKTT**.
- Lecture automatique en montant en voiture sur la station, pause en sortant ou en changeant de station.
- À chaque morceau, une carte de notification du jeu avec le titre, l'artiste et la vraie pochette.
- Une appli **Apple Music** dans le téléphone : en cours, lecture / pause, suivant, précédent, volume, aléatoire, et la liste de tes playlists. Tu peux conduire pendant que l'appli est ouverte.
- Commandes au clavier et à la manette (voir plus bas).
- Le volume ne règle qu'Apple Music, dans le mélangeur de Windows, pas le son du jeu.

## Prérequis

- GTA VI **1.0.2.1** avec **VISE 0.5.2** installé (avec son plugin `vise-luau`).
- L'appli **Apple Music** pour Windows (Microsoft Store), connectée à ton compte. Le mod la lance si elle est fermée.

## Installation

1. Décompresse le zip **dans le dossier du jeu**, là où se trouve VISE. Tu dois obtenir :
   - `plugins\apple-radio.asi`
   - `scripts\apple_music_phone.luau`
   - `scripts\apple-radio\tile.png` et `phone_icon.png`
2. **Recommandé :** déplace `plugins\vise-menu.asi` dans `plugins\.disabled\`. Ce menu reprend la croix de la manette à chaque image : tant qu'il est actif, la croix fait aussi bouger l'accueil du téléphone quand tu navigues dans l'appli. Tu perds le menu F4 / Insert de VISE.
3. Lance le jeu.

Pour désinstaller, supprime ces fichiers. WKTT revient dans la roue des radios.

## Utilisation

En voiture, ouvre la roue des radios et choisis **APPLE MUSIC**.

Dans le téléphone, ouvre l'appli **Apple Music**, puis choisis une playlist. Elle démarre, puis se met en pause jusqu'à ce que tu sois en voiture sur la station.

### Clavier (pavé numérique)

| Touche | Action |
|---|---|
| 4 / 6 | Morceau précédent / suivant |
| 5 | Lecture / pause |
| + / − | Volume ± 10 % |
| 8 | Réafficher la carte du morceau |
| 7 | Carte du jeu ↔ carte du mod |
| 9 | Ouvrir / fermer l'appli (si son icône n'apparaît pas) |

Ces touches ne marchent que sur la station APPLE MUSIC, sauf 9.

### Manette (en maintenant L3)

| Combo | Action |
|---|---|
| L3 + ← / → | Morceau précédent / suivant |
| L3 + ↑ / ↓ | Volume ± 10 % |
| L3 + R3 | Lecture / pause |

Le jeu reçoit aussi ces boutons : L3 klaxonne, et les flèches peuvent faire leur action habituelle.

Dans l'appli : croix pour naviguer, ← / → pour régler, A pour choisir, B pour revenir.

## Limites connues

- Uniquement en voiture : les radios du décor (appartements, motel…) restent muettes sur cette station.
- Lié à GTA VI 1.0.2.1 et VISE 0.5.2. Une mise à jour peut le casser.
- Le choix des playlists pilote la fenêtre d'Apple Music (UI Automation). Une mise à jour d'Apple Music peut le casser.
- Textes en anglais et en français : le mod suit la langue du jeu (français si le jeu est en français, sinon anglais).

## Compilation

Il faut Visual Studio 2022 Build Tools (C++) et le Windows SDK 10.0.26100.

```powershell
.\build.cmd      # build\apple-radio.asi
.\package.ps1    # dist\apple-music-radio-gta6-<version>.zip
```

Si Build Tools n'est pas au chemin par défaut, corrige la ligne `vcvars64.bat` de `build.cmd`.

## Licence

MIT, voir [LICENSE](LICENSE). Les en-têtes de `include\` viennent de VISE, sous leur propre licence MIT ([include/LICENSE-VISE.txt](include/LICENSE-VISE.txt)).

---

# Apple Music Radio for GTA VI (unofficial)

A [VISE](https://github.com/letilav0/VISE) mod that adds an **APPLE MUSIC** station to the radio wheel. In a car, on that station, your Apple Music (the Windows app) plays. An app in the in-game phone lets you pick a playlist, skip tracks and set the volume.

> Unofficial fan project, not affiliated with or endorsed by Apple, Rockstar Games or Take-Two. "Apple Music" is a trademark of Apple Inc.

## Features

- **APPLE MUSIC** station in the radio wheel. It takes the place of **WKTT**.
- Plays when you are in a car on the station, pauses when you get out or switch stations.
- A game notification card for each track, with title, artist and the real album cover.
- An **Apple Music** phone app: now playing, play / pause, next, previous, volume, shuffle and your playlists. You can keep driving while it is open.
- Keyboard and controller shortcuts (below).
- Volume changes Apple Music only, in the Windows mixer, not the game sound.

## Requirements

- GTA VI **1.0.2.1** with **VISE 0.5.2** (including its `vise-luau` plugin).
- The **Apple Music** app for Windows (Microsoft Store), signed in. The mod starts it if it is closed.

## Install

1. Unzip **into the game folder**, where VISE lives. You should get:
   - `plugins\apple-radio.asi`
   - `scripts\apple_music_phone.luau`
   - `scripts\apple-radio\tile.png` and `phone_icon.png`
2. **Recommended:** move `plugins\vise-menu.asi` to `plugins\.disabled\`. That menu takes the controller's D-pad back every frame, so while it is enabled the D-pad also moves the phone's home screen when you use the app. You lose VISE's F4 / Insert menu.
3. Start the game.

To uninstall, delete those files. WKTT comes back to the radio wheel.

## Usage

In a car, open the radio wheel and pick **APPLE MUSIC**.

On the phone, open the **Apple Music** app and pick a playlist. It starts, then pauses until you are in a car on the station.

### Keyboard (numpad)

| Key | Action |
|---|---|
| 4 / 6 | Previous / next track |
| 5 | Play / pause |
| + / − | Volume ± 10 % |
| 8 | Show the track card again |
| 7 | Game card ↔ mod card |
| 9 | Open / close the app (if its icon does not show) |

These keys only work on the APPLE MUSIC station, except 9.

### Controller (hold L3)

| Combo | Action |
|---|---|
| L3 + ← / → | Previous / next track |
| L3 + ↑ / ↓ | Volume ± 10 % |
| L3 + R3 | Play / pause |

The game also gets these buttons: L3 honks, and the D-pad may do its usual action.

In the app: D-pad to move, ← / → to adjust, A to select, B to go back.

## Known limits

- Cars only: world radios (apartments, motel…) stay silent on this station.
- Tied to GTA VI 1.0.2.1 and VISE 0.5.2. An update may break it.
- Playlist picking drives Apple Music's window (UI Automation). An Apple Music update may break it.
- In-game texts are in English and French: the mod follows the game's language (French if the game is in French, English otherwise).

## Building

You need Visual Studio 2022 Build Tools (C++) and Windows SDK 10.0.26100.

```powershell
.\build.cmd      # build\apple-radio.asi
.\package.ps1    # dist\apple-music-radio-gta6-<version>.zip
```

If Build Tools is not at the default path, fix the `vcvars64.bat` line in `build.cmd`.

## License

MIT, see [LICENSE](LICENSE). The headers in `include\` come from VISE, under their own MIT licence ([include/LICENSE-VISE.txt](include/LICENSE-VISE.txt)).
