<div align="center">

<img src="assets/logo.png" width="140" alt="ClaysValEngine">

# ClaysValEngine

Aim, pre-aim, angle holding and rhythm training, with the feel, the weapons and the maps of VALORANT.

**[Download the installer](https://github.com/clayprod/ClaysValEngine/releases/latest/download/ClaysValEngine-Installer.exe)**

<img src="assets/menu.jpg" width="900" alt="The main menu: Maps, Retake, Deathmatch, Arena, Rhythm and Skins Range">

</div>

This is a modified version of [ValEngine, by koalabrezo](https://github.com/koalabrezo/ValEngine), who made the engine and most of what is here.
It is a fan project, not affiliated with or endorsed by Riot Games. VALORANT and everything read from it belong to Riot Games.

## Install

You need 64-bit Windows 10 or 11, VALORANT installed and about 10 GB of free space.

1. Close VALORANT.
2. Download and open the installer. It is not signed, so Windows may warn you: choose "More info" and then "Run anyway".
3. Open ClaysValEngine. The first time, it reads the maps, the weapons and the sounds from your VALORANT, which takes a few minutes.

Only use it with VALORANT closed. It never opens or changes the game, but Riot gives no guarantee about programs like this one.

It is in English and in Brazilian Portuguese, callouts included: **General > Language**.

## What you can play

| | |
| --- | --- |
| **Maps** | 13 maps, each with its drills beside it |
| **Retake** | The spike is planted: take the site back against 5 bots, or keep it from them. First to 13 |
| **Deathmatch** | You against 13 bots, each one for itself, on any map |
| **Arena** | Bots from all sides, without end: they strafe, jump, crouch and come back |
| **Rhythm** | Shoot the orbs of a song, scored as in osu!, with five levels for each song |
| **Skins Range** | Still targets, to try weapons and skins |

### Drills

<img src="assets/drills.jpg" width="900" alt="The drills of a map, by what they train and by site">

More than 900 drills, listed by what they train and then by site:

- **Pre-aim:** bots that stand still in the spots players use, tight on the angle or out in the open, aiming at where you come out. *Whole route* takes
  you from the entrance to the back of the site, with a bot for each angle. *Most used spots* draws them by how often they are used, *Full clear* has all of
  them, and *Off angles*, *Rare corners* and *One area* go deeper.
- **Hold angles:** you hold an angle and enemies swing it from the side, one after the other, without end. In *Waves*, six of them swing the same corner
  close behind each other, tight and wide, and the round ends when they are down.
- **Aim:** duels, microflicks, target switching and moving targets.
- **Yours:** the ones you make in the editor, or import with the code of a friend.

Press **+** on any drill to add it to **My session**, which plays them one after the other, even across maps. **Mix 6** picks a varied session from
the list you are looking at.

To make your own, choose a map, press **Walk the map**, and open the editor from the Esc menu.

### Retake

The bomb site is drawn each round, and so is where everybody begins: attackers inside the site, and defenders on different ways into it. You begin on
a side drawn at random. Attackers that win go on attacking, and defenders that win take their place. When every attacker is dead, one touch defuses the
spike. The match goes to 13 rounds with two between the teams, and then the game goes to another map.

To practice a single situation, each map also lists its retakes one by one.

### Rhythm

No songs are included, because they belong to other artists. Download a beatmap from the osu! site (an `.osz` file) and press
**IMPORT FROM OSU!**, or drop the file into the `beatmaps` folder of the installation. You get five levels, from easy to extreme.

The weapon has the recoil and the spread of the game. To make every shot go to the crosshair, turn off *Recoil and Spread* in the options of the mode.

## What this version adds to the original

- The menu above: one card for each mode, and the drills inside the maps
- 559 drills on 13 maps, 156 angles to hold, each one also in waves, and sessions with drills of any map
- Bots that stand still in pre-aim drills, and spots drawn by how often players use them
- The Retake mode and the Arena mode
- Bots that peek by rank: wide, tight, crouching, one slice at a time, a shoulder or a jump to find out who is there; now and then they hold an angle
- The minimap: what you see, the enemies in sight, where each one was last seen, the reach of your steps and the callout of where you are
- Billboards on the walls of the maps, which can be turned off in **Video**
- X-ray (H), MSAA and anisotropic filtering
- osu! scoring and direct import of osu! beatmaps
- An installer, and an **Update** button that follows this repository

Thanks to luucabg for the 96 Ascent drills, the more natural Radiant bots and the Skins Range backgrounds, and to Axikop, mxziino, clock and
cyruswastaken for changes that came from their pull requests.

## Update

When there is a new version, the menu shows the **Update** button. Your settings, drills, songs and skins stay as they are.

After a VALORANT patch, if it says that the files could not be read, download the installer again and install it in the same folder.

## Mods

Mods are folders with a small Lua file, made or turned on in the **MODS** page of the menu. They are explained in [Mods](docs/MODS.md).

## Publish a version

Push to `main`. GitHub builds and tests it, and when the number in `VERSION` has no release yet it also makes the installer and publishes it. The last
part of that number is always higher than before.

After a VALORANT patch, first change the secret `VAL_AES_KEY` and the variable `VAL_GAME` (for example `13.11`) in
Settings > Secrets and variables > Actions.

The code is explained in [Architecture](docs/ARCHITECTURE.md) and [Testing](docs/TESTING.md).

## License

[GNU GPL 3.0](LICENSE), like the original. What it uses from others is in [THIRD_PARTY.md](THIRD_PARTY.md).
