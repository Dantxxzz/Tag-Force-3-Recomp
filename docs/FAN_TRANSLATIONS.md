# Fan translations (optional)

The recomp plays the original European disc (ULES-01183). If you want, you can also install a **fan-translated** copy of it: the
recomp does not require one and does not ship one. Which ISO you install is up to you.

## Brazilian Portuguese (PT-BR) by Juninfs

A complete PT-BR translation exists: **v3.0.0 (2022) by Juninfs**, with the Tag Force text tools by djmatheusito. Menus, story,
in-duel lines, card names and effects and graphics are translated; the tutorial and help are not. Topic and download (by the author):
[romhacking.net.br](https://www.romhacking.net.br/index.php?topic=1710.0). Thanks to the author; questions about the translation
itself go to them.

How to use it with the recomp (tested from version 0.8.11):

1. Apply `Patch.xdelta` to **your own** European ISO (ULES-01183) with xdelta (the author recommends xdeltaUI). This creates a
   new ISO; your original stays as it was.
2. In the launcher, pick the translated ISO and install it. The first start translates the game code again (about 2 minutes, once):
   the patch changes a few instructions, and the recomp notices that and redoes the translation by itself.

What to know before choosing it:

- On the language screen, **English becomes "Português"**. The patch deletes the French, German, Italian and Spanish files, so
  those choices are still listed but do not work: pick **Português**.
- The game has **one install folder** (`jogo_ULES01183`). Installing the translated ISO replaces the English install, and the other
  way round. To go back to English, install your original ISO again (the code is translated again, once).
- A few PC-specific text swaps the recomp makes in English menus (for example "Memory Stick" texts) do not apply to the translated
  text. Nothing breaks: those lines stay as the translator wrote them.
- Saves use the same folder in both versions. Back up `ms0/` before switching if you care about your save.

Other fan translations of ULES-01183 that patch the disc in the same way (text files plus an unencrypted `EBOOT.BIN`) should also
work, but only the PT-BR one above has been tested.

**An encrypted `EBOOT.BIN` does not work.** The recomp cannot read changes inside an encrypted `EBOOT.BIN`, so it would run the original
code with the translated text and crash on the language screen. The game warns before starting when it finds such a disc.
