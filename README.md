# LMMS with an editable chord table

This is an unofficial fork of [LMMS](https://lmms.io), the free music production software. LMMS has a fixed list of chords and scales. Here you can edit that list: change the chords, add your own, and give every note of a chord its own volume, panning and length. The arpeggiator, chord stacking and the piano roll all use your chords.

![The chord table editor with an eight-note arpeggio pattern, its Learn from MIDI and Play buttons](doc/chord-table.png)

> **Status (December 2026):** working and usable, based on LMMS 1.3.0-alpha.2. Built and tested only on Windows 11. There is no download yet; you have to build it yourself. The official LMMS project is not involved, so please do not report problems of this fork there.

## The idea

Riki Sluga (Rikislav) started the fork in November 2016 as an "enhanced arpeggio". In LMMS an arpeggio steps through the notes of a chord, and all its notes sound alike. If each note can be louder, softer, moved left or right, silent or random, a chord becomes a small pattern, and the arpeggiator becomes a simple sequencer.

It grew into two features:

1. **An editable chord table**, saved inside the song, with an editor and 40 ready-made arpeggio patterns.
2. **An extended MIDI controller**, meant to let notes, key pressure, program changes and pitch bend move a knob, not only MIDI control changes.

Work stopped in September 2018. LMMS moved on by almost 1,700 commits, and the old code no longer fitted.

## Where it stands now

In December 2026 Riki Sluga, the author of the original fork, took the work up again and commissioned Claude, Anthropic's AI assistant, to do it. Claude wrote the new code and ran the tests; Riki decides what to build and tries it out. The chord table was rewritten for the current LMMS instead of merging the old branch.

| Feature | State |
|---|---|
| Editable chord table, editor, 40 patterns | Done |
| Switching single notes off ("Active"), unfinished in 2018 | Done |
| Length of each note (new) | Done |
| Entering a chord by playing it on a MIDI keyboard (new) | Done |
| Listening to a chord or arpeggio from the editor (new) | Done |
| Extended MIDI controller | Not ported; the 2018 code is no longer published here |

Two problems of LMMS itself were fixed along the way: a crash when an arpeggio with a single note is repeated twice in the direction "Up and down", and a slowdown with very many objects.

## How to use it

### Open the editor

Choose **Edit > Chord table**. Or open an instrument, go to its chord and arpeggio tab, and click **Edit** next to a chord: the editor opens with that chord.

Point at any button or knob in the editor to see a short explanation of what it does. The window grows by itself to show all the settings of the notes, as far as the LMMS window allows; with many notes it scrolls sideways.

### Make your own chord

1. Click **New chord**, or select a similar one and click **Clone chord**.
2. Type a name and press Enter.
3. Click **Add note** for each further note and set its **KEY**, the distance in semitones from the note you play. A major chord is 0, 4, 7. Values from -30 to 30 are possible.
4. Select the chord in an instrument, under **STACKING** (all notes together) or **ARPEGGIO** (one after the other), and switch that section on.

Changes can be heard at once, also while the song is playing.

**Keeping the original.** If you change a chord, type a new name below it and press Enter, your version is added as a new chord at the end of the list, and the chord you started from goes back to how it was when you chose it. This keeps the built-in chords safe, which stock songs use. To rename the chosen chord itself, type the name and click **Rename**.

### Play a chord on your MIDI keyboard

1. Select the chord to replace, or make a new one.
2. Click **Learn from MIDI**.
3. Play the chord on your keyboard, all keys together or one after the other.
4. When you let go of all keys, the chord is entered with only the keys you played, each as its distance in semitones from a C:
   - the lowest C you played, or that lies between the keys you played: C-E-G gives 0, 4, 7; G-B-D (with C between B and D) gives -5, -1, 2;
   - if there is none, the C below the keys: E-G-B gives 4, 7, 11.

The status line below the buttons shows the keys played and the result. The notes get default settings, and the automation of the old notes is lost. **Undo learn** brings the chord back as it was, until the chords are changed in another way. Keys more than 30 semitones above that C are left out, and the status line says so. Click **Learn from MIDI** again to stop without changes. To keep the chord you started from, type a new name and press Enter: the learned chord is added as a new one (see "Keeping the original" above).

If no keyboard is found, connect it and choose the MIDI interface in **Edit > Settings > MIDI**, then restart LMMS: it looks for keyboards when it starts.

### Listen while you edit

- **Play chord** plays all notes of the chord together; **Play arpeggio** plays it as an arpeggio, with the settings of the arpeggio tab (range, time, gate, direction and so on).
- Click once to start and again to stop. Only one plays at a time.
- While it plays, every change is heard at once: another chord, a key, a knob, a note added or removed, a learned chord.
- It plays C4 on the instrument whose **Edit** button opened the editor, or else on the instrument window in front, or the first instrument track. Its name is shown before the buttons.
- "Play chord" holds the instrument's arpeggio off meanwhile. With "Play arpeggio", the instrument's stacking, if switched on, stacks each arpeggio note, as in the song.
- The song is not changed. If the song plays the same instrument at the same time, it also uses the editor's chord until you stop.

### Settings of each note

| Setting | What it does |
|---|---|
| **VOL** | Volume in percent of the note you play |
| **PAN** | Moves the note to the left or right, added to the panning of the note you play |
| **LEN** | Length in percent. In an arpeggio, notes can be shorter or longer. Stacked notes can only be shorter, and not while you hold a key live |
| **KEY** | Distance from the note you play, in semitones |
| **Active** | If off, the note is left out, as if it was not in the chord |
| **Silent** | The note keeps its place in the arpeggio but is not heard: a rest |
| **Random** | Key and panning are random each time, between minus and plus the values set |
| **Bare** | Only KEY is used (with Random, a random key); VOL, PAN, LEN and Silent are ignored |

All of them can be automated, like other LMMS knobs.

### Ideas to try

- **Accents:** give the notes of an arpeggio different volumes.
- **Stereo movement:** pan the notes alternately left and right.
- **Rests:** clone a note and make the copy silent.
- **Long and short notes:** set GATE to 100% and direction to "Up". Give a note a LEN of 200% and put a silent note after it.
- **Ready-made patterns:** they follow the standard chords at the end of the list. Most are named after their notes, such as `0.7.3.5`.

### In the piano roll

Your chords are also in the chord list of the piano roll. Placing a chord uses its notes and their lengths; hold Shift to place them one after the other. Chords with seven or more notes are listed as scales.

### Saving and sharing

- The table is saved **inside each song**. A new song starts with the built-in chords.
- **Save** writes the whole table to a `.ctd` file, and **Open** loads one. Opening replaces all chords of the song.
- **Reset table** brings back the built-in chords.
- Deleting a chord makes the instruments that use it play the first chord instead. Adding or deleting chords and notes can not be undone with Ctrl+Z.

## Good to know

- **Songs from official LMMS** open here and use the same chords as before.
- **Songs saved here** can be opened in official LMMS, but edited and added chords will not play correctly there.
- **Tables from the 2018 fork** can be loaded. PAN used to replace the panning of the played note and is now added to it, so such songs can sound slightly different.
- **Instrument presets** remember which chord they use, but do not contain the chord itself.
- It is based on an alpha version of LMMS. Keep copies of important songs.

## Building

Get this branch with its submodules and follow the LMMS guide, [Compiling LMMS](https://github.com/LMMS/lmms/wiki/Compiling). Nothing extra is needed for the chord table. It has been built with Visual Studio 2026 and Qt 6.8; other systems have not been tried.

## License and credits

GNU General Public License, version 2 or later, like LMMS; see [LICENSE.txt](LICENSE.txt). LMMS is made by the [LMMS developers](doc/AUTHORS). Original idea and fork: Riki Sluga.

---

*The original LMMS README follows.*

<div align="center">
	<h1>
	<img src="https://raw.githubusercontent.com/LMMS/artwork/master/Icon%20%26%20Mimetypes/lmms-64x64.svg" alt="LMMS Logo"><br>LMMS
	</h1>
	<p>Cross-platform music production software</p>
	<p>
		<a href="https://lmms.io/">Website</a>
		⦁︎
		<a href="https://github.com/LMMS/lmms/releases">Releases</a>
		⦁︎
		<a href="https://github.com/LMMS/lmms/wiki">Developer wiki</a>
		⦁︎
		<a href="https://lmms.io/documentation">User manual</a>
		⦁︎
		<a href="https://lmms.io/showcase/">Showcase</a>
		⦁︎
		<a href="https://lmms.io/lsp/">Sharing platform</a>
	</p>
	<p>
		<a href="https://github.com/LMMS/lmms/actions/workflows/build.yml"><img src="https://github.com/LMMS/lmms/actions/workflows/build.yml/badge.svg" alt="Build status"></a>
		<a href="https://lmms.io/download"><img src="https://img.shields.io/github/release/LMMS/lmms.svg?maxAge=3600" 	alt="Latest stable release"></a>
		<a href="https://github.com/LMMS/lmms/releases"><img src="https://img.shields.io/github/downloads/LMMS/lmms/total.svg?maxAge=3600" alt="Overall downloads on Github"></a>
		<a href="https://discord.gg/3sc5su7"><img src="https://img.shields.io/badge/chat-on%20discord-7289DA.svg" alt="Join the chat at Discord"></a>
		<a href="https://www.transifex.com/lmms/lmms/"><img src="https://img.shields.io/badge/localise-on_transifex-green.svg"></a>
	</p>
</div>

What is LMMS?
--------------

LMMS is an open-source cross-platform digital audio workstation designed for music production. It includes an advanced Piano Roll, Beat Sequencer, Song Editor, and Mixer for composing, arranging, and mixing music. It comes with 15+ synthesizer plugins by default, along with VST2 and SoundFont2 support.

Features
---------

* Song-Editor for arranging melodies, samples, patterns, and automation
* Pattern-Editor for creating beats and patterns
* An easy-to-use Piano-Roll for editing patterns and melodies
* A Mixer with unlimited mixer channels and arbitrary number of effects
* Many powerful instrument and effect-plugins out of the box
* Full user-defined track-based automation and computer-controlled automation sources
* Compatible with many standards such as SoundFont2, VST2 (instruments and effects), LADSPA, LV2, GUS Patches, and full MIDI support
* MIDI file importing and exporting

Building
---------

See [Compiling LMMS](https://github.com/LMMS/lmms/wiki/Compiling)

Join LMMS-development
----------------------

If you are interested in LMMS, its programming, artwork, testing, writing demo songs, (and improving this README...) or something like that, you're welcome to participate in the development of LMMS!

Information about what you can do and how can be found in the [wiki](https://github.com/LMMS/lmms/wiki).

Before coding a new big feature, please _always_ [file an issue](https://github.com/LMMS/lmms/issues/new) for your idea and suggestions about your feature and about the intended implementation on GitHub, or ask in one of the tech channels on Discord and wait for replies! Maybe there are different ideas, improvements, or hints, or maybe your feature is not welcome/needed at the moment.
