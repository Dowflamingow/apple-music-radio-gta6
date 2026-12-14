# Apple Music Radio for GTA VI (unofficial)

*[Version française plus bas](#français)*

Ever wished the radio wheel had *your* music on it? This [VISE](https://github.com/letilav0/VISE) mod adds an **APPLE MUSIC** station to GTA VI. Tune in from any car and your own Apple Music library plays, straight from the Apple Music app for Windows. It's your playlists, your favourite tracks, and the real album artwork in the game's own notifications.

It comes with a small **Apple Music app for the in-game phone**. Pick a playlist on the phone, get in a car and it is already playing. You can skip tracks or change the volume from the phone too, without letting go of the wheel.

> Unofficial fan project, not affiliated with or endorsed by Apple, Rockstar Games or Take-Two. "Apple Music" is a trademark of Apple Inc.

## Screenshots

![Now playing card with the album cover, in a car on the APPLE MUSIC station](docs/screenshots/now-playing-card.webp)

| The Apple Music tile on the phone | The phone app |
|---|---|
| <img src="docs/screenshots/phone-home.webp" alt="Apple Music tile on the in-game phone's home screen" width="300"> | <img src="docs/screenshots/phone-app.png" alt="Apple Music phone app: now playing, controls, volume, shuffle and playlists" width="300"> |

## 🧪 Testers wanted!

This is a young mod built and tested on **one** setup. It works there, but every PC, controller and Apple Music install is a little different. **Your tests are very welcome**, even a quick "works for me":

- 🐛 **Something broken?** [Open an issue](https://github.com/Dowflamingow/apple-music-radio-gta6/issues) and say what you did, what you expected and what happened. Attach `vise.log` (in the game folder). It tells me almost everything.
- ✅ **It works?** Say so in an issue or discussion too, with your setup (controller, screen, game language). Knowing what works matters as much as knowing what breaks.
- 💡 **Ideas?** Other languages, a better phone app or new controls are all welcome as issues or pull requests.

## Features

- 📻 **APPLE MUSIC station** in the radio wheel. It takes the place of **WKTT**.
- ▶️ **Plays by itself** when you are in a car on the station, and pauses when you get out or switch stations.
- 🖼️ **Now playing card** for each track, using the game's own notifications, with title, artist and the real album cover.
- 📱 **Phone app**: now playing, play / pause, next, previous, volume, shuffle and all your playlists. You can keep driving while it is open, like the stock phone apps.
- 🎮 **Keyboard and controller shortcuts** (below).
- 🔊 **Volume** changes Apple Music only, in the Windows mixer, never the game's own sound.
- 🌍 **English and French**, following the Vodka launcher's language.
- 🪶 **Light on performance**: nothing runs every frame unless you are on the station or using the app. The Apple Music side runs on its own threads, away from the game.

## Requirements

- GTA VI **1.0.2.1** with **VISE 0.5.2** (including its `vise-luau` plugin).
- The **Apple Music** app for Windows (Microsoft Store), signed in. The mod starts it if it is closed.

## Install

1. Grab the zip from the [latest release](https://github.com/Dowflamingow/apple-music-radio-gta6/releases/latest).
2. Unzip it **into the game folder**, where VISE lives. You should get:
   - `plugins\apple-radio.asi`
   - `scripts\apple_music_phone.luau`
   - `scripts\apple-radio\tile.png` and `phone_icon.png`
3. **Recommended:** move `plugins\vise-menu.asi` to `plugins\.disabled\`. That menu takes the controller's D-pad back every frame, so while it is enabled the D-pad also moves the phone's home screen when you use the app. You lose VISE's F4 / Insert menu.
4. Start the game and enjoy. 🎶

To uninstall, delete those files. WKTT comes back to the radio wheel.

## Usage

In a car, open the radio wheel and pick **APPLE MUSIC**.

On the phone, open the **Apple Music** app and pick a playlist. It starts, then waits until you are in a car on the station.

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

- **Cars only**: world radios (apartments, motels…) stay silent on this station.
- Tied to GTA VI **1.0.2.1** and VISE **0.5.2**. An update may break it.
- Playlist picking drives Apple Music's window (UI Automation). An Apple Music update may break it.
- The language comes from the Vodka launcher's settings; anything but French shows English.

Found another one? [Tell me](https://github.com/Dowflamingow/apple-music-radio-gta6/issues)!

## Building

You need Visual Studio 2022 Build Tools (C++) and Windows SDK 10.0.26100.

```powershell
.\build.cmd      # build\apple-radio.asi
.\package.ps1    # dist\apple-music-radio-gta6-<version>.zip
```

If Build Tools is not at the default path, fix the `vcvars64.bat` line in `build.cmd`.

## Contributing

Pull requests are welcome, from a typo fix to a new language. The code is small: `src/apple_radio.cpp` is the plugin (station, playback, controls), `src/music_ui.cpp` drives the Apple Music window, and `scripts/apple_music_phone.luau` is the phone app. Adding a language means one more table in the phone script and a couple of strings in the plugin.

## Credits & license

Built on [VISE](https://github.com/letilav0/VISE) by letilav0. Thanks for making GTA VI modding possible.

MIT, see [LICENSE](LICENSE). The headers in `include\` come from VISE, under their own MIT licence ([include/LICENSE-VISE.txt](include/LICENSE-VISE.txt)).

---

<a id="français"></a>

# Apple Music Radio pour GTA VI (non officiel)

Envie d'avoir *ta* musique dans la roue des radios ? Ce mod [VISE](https://github.com/letilav0/VISE) ajoute une station **APPLE MUSIC** à GTA VI. Mets-la dans n'importe quelle voiture et c'est ta bibliothèque Apple Music qui joue, directement depuis l'appli Apple Music pour Windows. Tes playlists, tes morceaux préférés, et les vraies pochettes dans les notifications du jeu.

Il y a aussi une petite **appli Apple Music dans le téléphone du jeu**. Choisis une playlist sur le téléphone, monte en voiture et elle joue déjà. Tu peux aussi passer les morceaux ou régler le volume depuis le téléphone, sans lâcher le volant.

> Projet de fan, non officiel. Il n'est ni affilié à, ni approuvé par Apple, Rockstar Games ou Take-Two. « Apple Music » est une marque d'Apple Inc.

## Captures

![Carte du morceau avec la pochette, en voiture sur la station APPLE MUSIC](docs/screenshots/now-playing-card.webp)

| L'icône Apple Music dans le téléphone | L'appli du téléphone |
|---|---|
| <img src="docs/screenshots/phone-home.webp" alt="Icône Apple Music sur l'accueil du téléphone du jeu" width="300"> | <img src="docs/screenshots/phone-app.png" alt="Appli Apple Music du téléphone : en cours, commandes, volume, aléatoire et playlists" width="300"> |

## 🧪 Testeurs bienvenus !

C'est un jeune mod, développé et testé sur **une seule** configuration. Il y marche, mais chaque PC, manette et installation d'Apple Music est un peu différent. **Tes tests sont les bienvenus**, même un simple « ça marche chez moi » :

- 🐛 **Un souci ?** [Ouvre une issue](https://github.com/Dowflamingow/apple-music-radio-gta6/issues) : ce que tu as fait, ce que tu attendais, ce qui s'est passé. Joins `vise.log` (dans le dossier du jeu), il dit presque tout.
- ✅ **Ça marche ?** Dis-le aussi dans une issue ou une discussion, avec ta config (manette, écran, langue). Savoir ce qui marche compte autant que savoir ce qui casse.
- 💡 **Des idées ?** D'autres langues, une meilleure appli téléphone ou de nouvelles commandes : issues et pull requests bienvenues.

## Fonctions

- 📻 **Station APPLE MUSIC** dans la roue des radios. Elle prend la place de **WKTT**.
- ▶️ **Lecture automatique** en voiture sur la station, pause en sortant ou en changeant de station.
- 🖼️ **Carte du morceau** à chaque titre, avec les notifications du jeu : titre, artiste et vraie pochette.
- 📱 **Appli téléphone** : en cours, lecture / pause, suivant, précédent, volume, aléatoire et toutes tes playlists. Tu peux conduire pendant qu'elle est ouverte, comme avec les applis du jeu.
- 🎮 **Raccourcis clavier et manette** (voir plus bas).
- 🔊 **Volume** : ne règle qu'Apple Music, dans le mélangeur de Windows, jamais le son du jeu.
- 🌍 **Anglais et français**, selon la langue du launcher Vodka.
- 🪶 **Léger** : rien ne tourne à chaque image tant que tu n'es pas sur la station ou dans l'appli. La partie Apple Music tourne sur ses propres threads, à l'écart du jeu.

## Prérequis

- GTA VI **1.0.2.1** avec **VISE 0.5.2** (avec son plugin `vise-luau`).
- L'appli **Apple Music** pour Windows (Microsoft Store), connectée à ton compte. Le mod la lance si elle est fermée.

## Installation

1. Télécharge le zip de la [dernière release](https://github.com/Dowflamingow/apple-music-radio-gta6/releases/latest).
2. Décompresse-le **dans le dossier du jeu**, là où se trouve VISE. Tu dois obtenir :
   - `plugins\apple-radio.asi`
   - `scripts\apple_music_phone.luau`
   - `scripts\apple-radio\tile.png` et `phone_icon.png`
3. **Recommandé :** déplace `plugins\vise-menu.asi` dans `plugins\.disabled\`. Ce menu reprend la croix de la manette à chaque image : tant qu'il est actif, la croix fait aussi bouger l'accueil du téléphone quand tu navigues dans l'appli. Tu perds le menu F4 / Insert de VISE.
4. Lance le jeu et profite. 🎶

Pour désinstaller, supprime ces fichiers. WKTT revient dans la roue des radios.

## Utilisation

En voiture, ouvre la roue des radios et choisis **APPLE MUSIC**.

Dans le téléphone, ouvre l'appli **Apple Music** et choisis une playlist. Elle démarre, puis attend que tu sois en voiture sur la station.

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

- **Uniquement en voiture** : les radios du décor (appartements, motels…) restent muettes sur cette station.
- Lié à GTA VI **1.0.2.1** et VISE **0.5.2**. Une mise à jour peut le casser.
- Le choix des playlists pilote la fenêtre d'Apple Music (UI Automation). Une mise à jour d'Apple Music peut le casser.
- La langue vient des réglages du launcher Vodka ; toute autre langue que le français affiche l'anglais.

Tu en trouves une autre ? [Dis-le-moi](https://github.com/Dowflamingow/apple-music-radio-gta6/issues) !

## Compilation

Il faut Visual Studio 2022 Build Tools (C++) et le Windows SDK 10.0.26100.

```powershell
.\build.cmd      # build\apple-radio.asi
.\package.ps1    # dist\apple-music-radio-gta6-<version>.zip
```

Si Build Tools n'est pas au chemin par défaut, corrige la ligne `vcvars64.bat` de `build.cmd`.

## Contribuer

Les pull requests sont les bienvenues, d'une faute de frappe à une nouvelle langue. Le code est court : `src/apple_radio.cpp` est le plugin (station, lecture, commandes), `src/music_ui.cpp` pilote la fenêtre d'Apple Music, et `scripts/apple_music_phone.luau` est l'appli téléphone. Ajouter une langue, c'est une table de plus dans le script du téléphone et quelques textes dans le plugin.

## Crédits et licence

Construit sur [VISE](https://github.com/letilav0/VISE) de letilav0. Merci d'avoir rendu le modding de GTA VI possible.

MIT, voir [LICENSE](LICENSE). Les en-têtes de `include\` viennent de VISE, sous leur propre licence MIT ([include/LICENSE-VISE.txt](include/LICENSE-VISE.txt)).
