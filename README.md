# TO:R Editor

**January 1, 2027 · Build Standalone Project**

A free, unofficial Windows editor for Tactics Ogre: Reborn. Edit battles, maps, cutscenes, game data, AI and art, and use Integrated Mods to configure gameplay changes per project.

## Install and start

1. Install Python 3.10 or newer and enable **Add python.exe to PATH** in the installer. Use a current desktop browser with WebGL 2 and BC7 texture support for 3D and texture previews. The editor uses Python's standard library, including when it builds Special Class Change artwork and the AI Plus buttons.
2. In Steam, right-click **Tactics Ogre: Reborn → Manage → Browse local files**. Extract this ZIP so the `editor` folder sits next to `Tactics Ogre Reborn.exe` and `Data`.
3. Open the top-level `editor` folder and double-click **Start Editor.bat**. The `backend` subfolder holds the Python support files. Keep the console window open. The editor opens in your browser at `http://127.0.0.1:8642/` or the next available port. Check the **Game Data** path before editing. If the editor is outside the game folder, point it at your copy from a terminal in the editor folder:

   ```powershell
   python serve.py --data "D:\SteamLibrary\steamapps\common\Tactics Ogre Reborn\Data"
   ```

The editor runs locally and needs your own Windows game installation. Runtime mods are matched to supported executable versions, including Steam **1.0.8.0**. The Apply preview reports unsupported options for the selected executable. A game update may require an updated loader.

**Upgrading an existing editor:** Close the old editor and keep a copy of its entire folder. Extract the new editor and carry over `projects`, `backups`, and `maps` for the same game installation. Preserve the hidden state files in `projects` so the editor can recognize the files and loader it previously installed.

## Save, apply, and restore

### Custom spell animations

Open a project and choose **Stats & Values → Spells & abilities**. Select a spell, then **Customize visual**. The source list includes project animations, existing abilities and stock sequences with no known ability binding. Select a source to preview it. The editor shows which abilities in your project use it.

To make a new animation, give it a name. On a track with visual cues you can select a different component, change its tick, add another cue or remove one. **Compare with original** switches back to the selected spell’s current animation. **Create from same and assign** adds an independent sequence to the donor’s bank and equips the selected spell with it. **Assign source animation** reuses an existing visual. Choose **All versions, including XL** when you want to replace a distinct alternate or XL caster visual too.

Use **Save** to keep the animation and its name in the project. It then appears under **Project animations** for other abilities. Use **Files → Apply project to the game** to test it in battle. The preview approximates some screen effects and lighting. Damage, targeting, status and MP cost belong to the ability record and can be edited separately.

### Project files

1. Choose **Files → New project…** or **Load project…** before editing. Save your changes into that project. With no project open, saving writes directly to the selected game folder.
2. Close the game. Choose **Files → Apply project to the game…**, review the destination and proposed changes, then confirm. Wait until Apply finishes before launching the game. Runtime features take effect on the next launch.
3. To switch projects, use the Apply option to take out the previous project's other files. To return to the backed-up files, use **Files → Restore originals…**.

**New project** starts with the game data from before project changes, including edits saved directly to the game before the project was applied. Use **Save project as…** to copy the open project's edits. Opening either project leaves the installed game as it is until you apply a project.

Special Characters Can Change Class is a project setting. Use **Create project…** in its panel if you have no project open. **Enable Special Class Change** also enables Mod Preparation and unlocks the beast-family and recruitment options.

Keep a separate copy of important saves. The editor backs up game files it changes, and a save made while a mod is active can still depend on that mod's items, skills, or classes. For a read-only preview, start with `python serve.py --readonly`.

If a file changes while you’re editing it, Save lists the affected files and asks whether to replace them with your open edits. Cancel keeps your edits open. If the project or its generated mod layout changes, reload the project before editing those files.

Recruits added under **Cutscenes → After events** join your side at level 1 by default. Set a different joining level in the form. Existing recruitment entries with the wrong unit template, an enemy team or a zero level offer **Repair recruit…**. Save and apply the project after repairing. For item rewards, check that the item appears in **Events on the ending path** before saving.

When you add a unit in **Battles**, Save checks that the stage will load enough units for it to appear. An older project that shows a **Load N** warning can use that button to correct the stage count. Save and apply the project afterward.

## What to open

| Where | What you can edit |
| --- | --- |
| **Battles** | Formations, units, loadouts, loot, AI, finishers, objectives, and battle rules |
| **Cutscenes** | Cast, dialogue, movement, commands, linked battle scenes, and after-events |
| **Maps** | Terrain, elevation, block sides, objects, and the map library |
| **Stats & Values** | Classes, items, equipment, spells and abilities, character sheets, AI editing, spell and skill sets, crafting, and auto loadouts |
| **Stats & Values → Others** | Shop inventory, combat formulas, equipment sets, hiring rules, the Warren Report, and other tables |
| **Integrated Mods** | Rush Mode, Menu Controls, AI Plus, Multiplayer, Versus Mode, Mod Preparation, restored spells and classes, and Hard Mode and Cheat options |
| **Files** | Projects, project merges, art imports and exports, Save Editor, and restore tools |

**Formulas:** Open **Stats & Values → Others → Formulas** to edit HP Damage, Accuracy, HP Healing, and MP Damage weights. Each profile lists its stock values and the equipment and effect records that currently reference it. Select a record from **Used by** to open it. Save and apply the project to use your changes in game.

**Create a class.** Open **Files → Art importer/exporter → Create new class**. Choose the class whose rules you want to copy, enter the in-game name and description, then choose its artwork. You can keep the base class art, reuse a saved project character, or import body sheets and a portrait. The preview shows the new class number and whether it can share the base class mark. Save the preview to your project, then use **Files → Apply project** to test it. You can edit the class later in **Stats & Values → Classes**.

**Create skills, spells, items and equipment.** In **Files → Art importer/exporter**, choose **Create skill or spell** or **Create item or equipment**. Choose an existing entry to copy, enter the in-game name and description, and reuse its icon or import a 64 × 64 PNG. Spell creation can also create a linked spellbook. Equipment copied from a relic inherits the donor's upgrade rules and appears in the Save Editor's relic picker after Apply Project.

**Preview a custom weapon.** Export the base weapon sheet, keep its layout and frame positions, then import your edited PNG. The preview plays the base and new weapon on the same character. Switch directions, pause or step through the attack to check the hand placement. The new weapon uses the donor's timing and projectile settings. Check projectile flight and impact in battle.

**Import character helpers:** In **Files → Art importer/exporter**, choose **Import character** or **Create an independent character**. Beneath the body sheets, enable **Use my own aura and mask sheets** to supply PNGs at the displayed native sizes. Supplied sheets use their full RGBA channels and appear in the rebuild preview. Export with helper artwork enabled to obtain matching templates.

**Add an icon:** Use **Files → Art importer/exporter → Add new icon**. Choose the icon type and a 64 × 64 PNG, preview it, and add it to the project. Select its name in the record's **Custom icon** picker. For an active ability, use its linked effect. Save, then apply the project. Imported icons can be exported as PNGs from the art viewer.

**New classes in Change Class:** Make a class with **New class from this one** on a real class such as Cleric or Knight, never an "(unnamed)" row: those have no race permissions. The game only lists classes the player has unlocked and never unlocks a new one, so new classes get **Always available in Change Class** ticked; the editor's game loader then lists them. Apply the project and restart the game.

**Share a project with players:** Open the project and choose **Files → Build Standalone Project…**. Enter a name, a version and a description. The editor puts one ZIP into `editor/standalone`. Players extract it beside `Tactics Ogre Reborn.exe` and start the game. They don't need the editor. The ZIP holds your changes and your own art, not the game's files. Before you get it, the editor rebuilds every file from the ZIP and compares it with what Apply writes. Rush Mode and Versus Mode are left out. The read me in the ZIP lists the integrated mods you used. Please put the same list on your mod page.

**Play a standalone project:** Choose **Files → Restore originals…** first, then extract the ZIP beside the game. While it is there, the game plays it and not the project you applied. When you apply a project, the editor asks and moves the standalone mod into a **Switched off** folder beside the game.

**Use somebody's standalone project:** Choose **Files → Open a standalone project…** and pick the ZIP. It opens as a project of its own that you can change, apply and build again. To put it into the project you have open, choose **Files → Add a standalone project…** instead. The result is a new project, and both stay as they are. Repeat it to add more mods. The editor only asks where both changed the same thing. The read me of the combined project names every mod in it and its author. Rush Mode and mods that weren't made with this editor can't be added.

**Share a project with other authors:** Zip the individual folder under `editor/projects` that contains `project.json` and `files`. The recipient extracts that folder under their own `editor/projects`, then loads and applies it. Use **Files → Merge Projects…** to review conflicts before combining edits. Review exported art packages and project files for third-party game assets before sharing them.

**Edit a game save:** Open **Files → Save Editor…** and choose a profile and slot. The save editor reads names and art from the installed game. It can edit your army, inventory, campaign records, faction reputation, shop level, and the Auto-battle and Chariot Tarot unlocks. See the [Save Editor guide](docs/Save%20Editor.md) for supported save layouts and backups.

## Shop Hiring

Open a project and choose **Integrated Mods → Menu controls → Shop hiring** or **Stats & Values → Others → Shop hiring → Hiring roster**. Both views edit the same project settings. Choose **Fixed roster** to fill the shop's ten Hire slots, **Random pool** to draw ten offers, or **Game default** to turn off custom hiring. The random pool can include custom choices, recruitable large monsters, or both. You can reroll after a battle, when reopening Hire, or at both points.

The **Character or pool** picker accepts generic and special character sheets. A special character's sheet supplies its identity and appearance. Save and apply the project, then restart the game to see the new offers.

## Rivals of Valeria

On Steam 1.0.8.0, open **Integrated Mods → Rivals of Valeria → Encounter chances** to enable recurring enemies. A soldier you defeat may survive, remember your party and return with new abilities or companions. The first clue is a familiar name and a **RIVAL** badge. Select the badge with Help to learn more.

Tracking starts after the three opening tutorials, when you receive your first troops. Tynemouth Hill is the first eligible story battle. On an existing campaign past the tutorial, tracking starts with your next eligible battle.

Open **Warren Report → Rivals** using the crossed blades below People to read about your encounters. Entries are in English. Existing Rivals players should finish suspended battles and reapply their projects after updating. The report loads portraits and walking sprites directly from your game as you open entries.

Back up your saves and keep a separate manual slot. Rival history travels with your save. Saving with Rivals disabled or an older loader can erase that history. See the [Rivals guide](RIVALS.md) for setup, compatible mods and a separate section with spoilers.

## Tactics Ogre Class Experience Mod

On Steam 1.0.8.0, open **Integrated Mods → Tactics Ogre Class Experience Mod**. The default battle rate is 15% of the character EXP share. At Union Level, the linked rate lets deployed units train a lower class. A class can reach the lower of the character level, Union Level and 50. The five Class EXP Charms grant fixed amounts independent of the battle rate.

**Use character level for active-class skill access** starts enabled. Turn it off to require earned class levels even in the current class. Each unit’s learned skills are rebuilt from its class levels when a save loads and when it changes class. Skills from the current class above its class level, and skills learned before this mod, do not carry over to other classes. Weapon skills always carry over. Lord can still use any skill learned in a class the unit has levelled. Spell access always follows the current class. Back up your saves before enabling this mod.

Filling empty enemy skill slots using class levels starts enabled. Scaled battles default to rating 6 in Chapters 1–4 and 8 in the epilogue. Choose ratings from 0 to 10. A unit override takes precedence over the battle rating, followed by chapter defaults. Rating 0 uses the current class alone. Higher ratings draw on additional classes allowed by the unit’s class selection and the class pool settings. Recruits retain eligible progression within player level caps.

In the Versus tournament setup, each generated team can use its own rating or keep its original loadout. The default rating is 7. Imported save teams keep their selected skills. Apply your project before creating a bracket.

## PSP Random Battles

**Give enemies elements** fills empty elemental affinities in restored random battles. The odds follow the enemy's class. Existing affinities are preserved. This setting starts enabled when you use PSP Random Battles.

On Steam 1.0.8.0, open **Integrated Mods → PSP Random Battles**. Choose which locations can trigger encounters and use either the original encounter chances or a fixed percentage. **Smart Encounters** rolls only at your chosen destination. The page also controls retreat, party-level scaling, restored encounters and default bonus objectives. Save and apply the project before launching the game.

## PSP ranked support skills

On Steam 1.0.8.0, open **Integrated Mods → PSP Restoration** to enable **Loremaster skills** or **Elemental Augment skills**. Each family has its own toggle and settings. The nine Loremaster skills match the opponent’s creature family. The eight Augments match the action’s element. Matching skills can earn XP from the same action.

Expand the settings beneath either toggle to adjust attack, defense, healing, MP damage, the trained rank cap and extra ranks from equipment. Both trained caps default to 40 and can be set from 1 to 40. Loremaster also lets you set how much each matching rank reduces effective loyalty for recruitment. Save and apply the project, then restart the game.

Under **PSP equipment**, select **Equipment spells**, **Elemental Augment equipment bonuses**, or **Loremaster equipment bonuses**. Selecting a toggle offers to enable its prerequisite. Turning off a prerequisite also turns off its equipment effects.

On Steam 1.0.8.0, 71 items regain their original spells and charges, 143 items can grant Elemental Augment ranks, and 37 can grant Loremaster ranks. Ten relics keep their Reborn +30 weapon proficiency alongside their PSP bonus. Equipment with a conflicting custom rank or spell keeps that value.

## Expand Skill & Spell Slots

On Steam **1.0.8.0**, open a project and enable **Integrated Mods → Expand Skill & Spell Slots**. It adds a second row of four slots to Spells and Skills in Unit Details. The Battles editor exposes the extra slots for roster assignments. The Save Editor uses the expanded slots after you apply the project.

Hard Mode's random enemy skills and spells can fill vacant slots in both rows. Save and apply the project, then restart the game. Proficiency II uses the same equipment hooks and cannot be enabled alongside this version.

## Large battles and overworld encounters

Open a project and go to **Integrated Mods → Menu controls → Large battles**. **Expanded Battle Limit** raises the total from 30 to 62. The Battles editor uses that limit for roster edits and counts player deployment slots, allies including guests, and enemies together. Save and apply the project to use those slots in game. The mod works with Steam 1.0.8.0. Battles using the extra slots support Chariot and disable Battle Suspend.

Under **Integrated Mods → Hard Mode → Overworld encounters**, enable **The Final Showdown**, **The Walking Dead**, or both. Each fight enables the larger limit and allows 12 players against 50 enemies. The two roads branch from Tynemouth Hill. Both fights are replayable by default. Save the project, apply it, and restart the game. To remove either encounter, clear its toggle, save, and apply again.

On Steam 1.0.8.0, enable **One-time battle** for either encounter in Hard Mode or for a custom event in World Map. A victory marks the event complete in that save and switches it to the cleared map marker. The location and roads stay open, and you can still retry after retreating. Completion is tied to the event slot, so replacing a cleared one-time event in the same slot keeps that save’s completion.

## World Map

Open a project and choose **Stats & Values → Others → World Map**. Drag a marker to move it and its roads, or select a location to change its name or enter coordinates. Check **One-time battle** before selecting **Add battle event** to make the new encounter clear after its first victory. You can also change this setting in the event's details. Choose a battlefield and set 1–12 player deployment slots. The event copies the template terrain and starting enemies. The event name appears on the linked battle roster, battlefield map and pre-battle cutscene. Save the world map to open those links. On the cutscene link, choose the chapter and use **Add cutscene** to author that chapter's opening scene. Save your cutscene and terrain edits from the main editor. The east and west locations share slots with the two Hard Mode encounters. The southern location is independent.

**Save map changes** stores the layout in the project. **Apply Project** writes it to your game. Remove an event or restore an original location in World Map, save, and apply again to take the change out of your game.

**Integrated Mods → Mod Preparation → World Map Event Expansion** raises the limit to 39 custom events on Steam 1.0.8.0. World Map offers to enable it when you run out of standard event sites. Each event’s details show its campaign unlock trigger and connecting road separately. The three standard sites unlock with Tynemouth Hill. Each expanded site inherits the unlock flag of its assigned stock location.

Select a custom event’s **Unlock condition** to choose a stock location opening, a campaign milestone, or one of 25 Warren Report Talk topics. A Warren Report trigger activates when you read the selected topic. Roads require both endpoints to be open. Select **Use event default** to restore the slot’s original trigger.

In **Maps → Backdrop**, choose and preview the scenery that appears behind the battlefield. New events inherit their template’s backdrop. Save the backdrop change with the map, then apply the project to use it in game.

## Lift and Throw

On Steam 1.0.8.0, enable **Integrated Mods → Miscellaneous → Lift and Throw**. Save and apply your project with Reborn closed. This option is off by default.

- Lift an adjacent ally or enemy before or after moving. Lifting costs no action. Large units, Steadfast and Leaden prevent pickup.
- While carrying someone, **Throw** replaces Wait. Use **Back** to undo movement made after lifting, then **Put Down** to return the unit to its original tile. Throwing spends your action.
- A blue arc means the unit can land there. A red arc means the throw is blocked. Downhill throws can reach beyond the gold area. A steep drop can deal fall damage based on movement type. Pits can be fatal.

Finish the throw or put the unit down before suspending or using the Chariot Tarot.

## Retro Sprite Mod

Filters Reborn’s sprites and scenery to look like the PSP version. On Steam 1.0.8.0, open a project and go to **Integrated Mods → Menu controls → Retro Sprite Mod**. Enable it, save and apply the project with the game closed.

- **F5** switches unit sprites, cutscene animations and world-map Denam between PSP and Reborn.
- **F6** switches battlefield terrain and objects between PSP and Reborn.

Each launch starts with PSP-style sprites and Reborn scenery. Both switches work independently. In co-op, use **Shift+F6** for the original co-op shortcut. Scenery can show **(pending)** until a battlefield is drawn.

## Rush Mode

Open **Integrated Mods → Rush Mode**, enable it, save, and use **Apply Project**. Then restart Reborn. Without an open project, close the game first: saving installs it directly. Rush Mode is optional and requires Steam 1.0.8.0.

A run starts with one random unit. Choose each battle from three, win a unit, equipment, spells, items or gold after every victory, and see how far you get. Up to twelve of your units fight in a battle, and Auto Battle is there from the first one.

- **Rush** on the title menu is the casual run. Save and load as you like.
- **Iron Mode** keeps one save that you cannot go back on. It has no Retreat in battle, and a lost battle ends the run.
- In both modes you can leave the party formation again. That does not count as a retreat.
- **Between battles** you can visit the shops, Deneb's Emporium, the Palace of the Dead (a challenge for the next battle, with a prize) and the Chaos Gate (traits).
- **Withdraw** saves the run and returns to the title menu. **Continue Run** picks it up again. A quick save made during a battle appears there as **Continue Battle**.
- **Rush Options**, on the title menu's Rush and Iron Mode pages, hold the settings for runs: rivals, throwing units, enemy AI, downhill archers, upgraded generics, random music, a Legendary start and unlimited battle rolls.

Runs have their own save files, whose names begin with `RUSH` or `IRON`. Story saves are not touched, and the Save Editor lists only story saves. Rush Mode's own screens are in English.

Other mods in the applied project that change battles, classes or equipment also apply during a run. Rush Mode cannot be combined with the AI tournament **Versus Mode**.

Rush Mode adds `rush-mode.dat` beside the game executable. It holds the mode's own numbers, such as starting places and prizes. Names, pictures, music and voices are read from your game installation while you play. The game keeps `rush-options.ini` and `rush-maps.ini` for your settings and the last maps. Disabling Rush Mode and applying again removes the mode; your runs stay in the save folder.

## Local multiplayer

Open **Integrated Mods → Multiplayer**, enable it, save the project and use **Apply Project**. Restart Reborn. Multiplayer is optional and requires Steam 1.0.8.0. It runs on one PC with a shared screen. Player 1 can use the keyboard and mouse. Players 2–4 use XInput controllers. Use **Options → Controls → Assign Controllers** to set their order. Missing controllers get temporary AI cover.

Use a separate save and finish each battle in one sitting. Multiplayer enables the expanded battle capacity and its suspend restriction. Leave the editor’s AI tournament **Versus Mode** off for this project. Fast Forward is optional.

- **Co-op.** During formation, open **Multiplayer** below AI or press **F10**. Choose **Settings** for player count. **Assign by Tile** previews the split. Confirm to replace individual assignments and AI orders. Highlight a unit and press **1–4** to give that player control. During battle, use the AI menu to change a unit’s controller or AI orders.
- **Versus.** Open **Settings** on the world map to choose sides. At your current location, choose **Versus** beside Training. Draft armies from one roster. Confirmed choices leave the pool. Leave at least one fighter for each remaining army. Try Tynemouth Hill first.
- **Free-for-All.** Enable this in Settings for separate armies and a last-army-standing match. Three or four full armies need 36 or 48 available fighters. Most maps support up to 12 per army. Two-player Rhea Boum Aqueduct allows six per side. Bring flyers or ranged units when Objectives warns about divided terrain.
- **Command Swap.** In regular battles, split the controllers between Party and Enemies. For solo play, turn off Free-for-All, turn on Command Swap and choose one player to fight your deployed party. The game still checks victory from the original party’s perspective. Try this in Training first.

Apply Project builds `multiplayer-ui.bin` beside the game executable from the selected installation and the custom multiplayer icons. Keep this file local. Disabling Multiplayer and reapplying removes the cache. Controller order is saved separately in `training-controllers.ini`. Team settings last for the session.

## Versus Mode

Enable **Integrated Mods → Versus Mode** and save the project to unlock the top-bar **Versus** button. When you first open Versus, the editor offers to enable Expanded Battle Limit for 24 vs 24 and 30 vs 30 tournaments. You can decline and play 3 vs 3, 6 vs 6, or 12 vs 12. Apply the project and restart the game before queuing a fight.

Build teams from saves or generate themed squads, then queue a fight at **Almorica Castle → Versus**. Open **Match queue** to run a four-team or eight-team tournament, follow results, and enable automatic progression. See the [Versus Mode guide](docs/versus-runtime.md).

## Troubleshooting

- **The browser says Connecting:** Keep the console window open and check the address printed there. The first load of a project may take longer while its Integrated Mods are prepared.
- **Changes are missing in game:** Check **Game Data** against Steam's local files, confirm that the intended project was saved and applied, then restart the game. Runtime options install `dinput8.dll` and `menu-mods.ini` beside the game executable. If the runtime initialized, look for `menu-mods.log` there.
- **Another loader is already installed:** The Apply message identifies the file it could not take over. Keep that message when reporting a problem.
- **Reporting an issue:** Include this ZIP's release date, your game version, the editor tab or mod, and the steps that reproduce it. Include the relevant error or log excerpt.

The [editor reference](docs/Editor%20reference.md) includes detailed workflows and development notes. Some entries describe older builds.

## Use, sharing, and credits

Copyright © 2026 TO:R Editor contributors.

TO:R Editor is free and its code is licensed under [GNU GPL version 3](LICENSE). You can use, modify, and redistribute it under that license. Keep the applicable notices, identify your changes when distributing modified versions, and make the corresponding source available when distributing a compiled build. The editor source and [Windows loader source and build instructions](loader-source/README.md) are included here. See [Third-party notices](THIRD-PARTY-NOTICES.md) for the upstream credits and terms.

TO:R Editor is an unofficial community project independent of Square Enix. Tactics Ogre: Reborn and its game assets belong to their respective rights holders. The GPL grant applies to the editor code. Integrated Mods can build textures using artwork from your local game installation.

**Warranty and liability.** The editor is provided as is, without warranty. See sections 15 and 16 of the [license](LICENSE).
