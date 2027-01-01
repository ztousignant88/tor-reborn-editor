"""Build Standalone Project: a project as one ZIP that other players extract beside the game.

The ZIP holds differences to the player's own game and the author's work, never the game's files.
server.py   requests of the editor, starts the worker and follows it
worker.py   one build in a process of its own: apply_result -> package -> compare -> ZIP
apply_result.py, clean_game.py   what "Apply" would write into an untouched game
package.py, delta.py, pictures.py, containers.py   the file standalone-project.dat
mods.py, texts.py   the integrated mods it uses, read me and licence
search-1.0.8.bin, stock-1.0.8.bin   checksums and positions of the game's files, no content
"""

# The loader in a shared ZIP has to be one that was published, with its source code. True only in a published editor.
PUBLISHED = True
EDITOR_LINK = 'https://github.com/ztousignant88/tor-reborn-editor'
PACKAGE = 'standalone-project.dat'
