/* A standalone project: a mod made with the editor that people install by extracting a zip into the game's folder.
 * If standalone-project.dat lies beside the game, its files are made once from the player's own game, kept in the folder
 * Standalone, and handed to the game when it asks for them. Nothing in Data is written, saves are never looked at.
 *
 * Standalone looks like the game's folder: settings, extra files and logs lie in it, changed game files in its Data. The
 * modules of this loader need not know. Once the files are ready, GetModuleFileNameW tells them that they are in that folder,
 * and CreateFileW opens the mod's file where there is one and the player's own file everywhere else. */
#ifndef STANDALONE_H
#define STANDALONE_H
#include <windows.h>

enum { STANDALONE_NONE, STANDALONE_READY, STANDALONE_FAILED };

/* While the game's program is being loaded: takes over its three questions about files, and the two functions above for
 * this loader, if there is a standalone project. Without one nothing at all is changed. */
void standalone_attach(HMODULE module);
/* Makes the files ready if that has not happened yet, and says how it went. Shows a message if something is wrong. */
int standalone_begin(void);
/* One line for the log. */
const char *standalone_note(void);
#endif
