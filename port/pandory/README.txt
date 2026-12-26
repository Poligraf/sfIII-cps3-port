STREET FIGHTER III: NEW GENERATION  -  Pandory DX port (test build)

What it is: the CPS3 arcade game (Asia 970204), run from the decompiled arcade program. It is not an emulator.
Upstream: https://github.com/gibletto/sfIII-cps3-port (AGPL-3.0). Pandory DX changes: https://github.com/Poligraf/sfIII-cps3-port, branch pandorydx.

WHAT YOU MUST ADD YOURSELF
  Your own ROM set, MAME's non-merged sfiiin.zip (it holds the BIOS sfiii_asia_nocd.29f400.u2 and the sfiii-simm*.* files):
      <card>/pandory/sfiii/roms/sfiiin.zip
  The game and the ROM stay as they are; nothing is unpacked. The settings are saved next to the zip (eeprom.bin, settings.ini).

FIRST START
  The ROM is read into memory (about 75 MB); the first picture can take a few seconds. Do not switch off.

CONTROLS (the cabinet's keys)
                      Player 1                 Player 2
  Move                arrows                   PageUp PageDown Home End  (up down left right)
  Punches (L M H)     A  B  C                  K  L  M
  Kicks   (L M H)     D  E  F                  N  O  P
  Start               1                        2
  Coin                Select (I)               Select (9)      (a cabinet without Select does not need it: see Start)
  START ALSO PUTS IN A COIN: a press of Start gives a credit and then starts, so one button is enough.
  Hold Start, then press (the button is not sent to the game):
      button 1 (A / K)   operator test menu on/off (settings, difficulty, FREE PLAY)
      button 2 (B / L)   service coin (a free credit)
      button 4 (D / N)   QUIT the game
  Escape also quits on a PC keyboard. The volume knob sets the volume.
  Tested through the game's own input words (qemu, scripted keys): every button above, both coins, Start, the three shortcuts.
  Not tested on the device.

SCREEN
  Default: the game's 384x224 picture, square pixels.
    640x480 screen:   scaled to fit on the GPU (an integer 1x would be a small picture)  -> 640x373
    1280x720 screen:  whole-number 3x, sharp                                              -> 1152x672
  settings.ini (next to eeprom.bin):  SCREEN = SQUARE | 4:3   (4:3 gives the pixels the shape the arcade monitor did: 640x480 fills the screen)
                                      SCALE  = AUTO | INTEGER | PERFECT | FIT
  The launcher can also set SFN_SCALE=auto|integer|fit and SFN_SHAPE=square|43.
  Other sizes (384x224, 336x240, 1024x600): not done.

REGION AND SETTINGS
  The game takes its region from the BIOS (Asia). settings.ini has a REGION line (JAPAN, ASIA, EUROPE, USA, HISPANIC, BRAZIL, OCEANIA); it
  applies at the next start. Hold Start + button 1, choose CONFIGURATION to change difficulty, coins and free play. Delete eeprom.bin to reset.

FILES IT CREATES
  roms/eeprom.bin, roms/settings.ini, sfiii.log (this test build logs by default: put an empty file named "nolog" in the game folder to stop it).

SWITCHES (in the launcher)
  SFN_PROFILE=1    frame timing every 120 frames to the log (on in this test build)
  SFN_THREADS=n    threads that draw the picture, 1 to 4 (default: the number of CPU cores, at most 4; 1 = the game thread alone)
  SFN_VBLANK=0     pace the game with a timer instead of the panel's refresh (default: it follows the refresh, 59.52 Hz, so no picture is lost or shown twice)
  SFN_FRAMESKIP=0  never skip a picture (default: a frame that ends more than half a frame late leaves the next picture undrawn; game and sound go on)

Built with Linaro GCC 6.3.1 against the device's SDL 2.0.7. Licence: AGPL-3.0 (LICENSE.txt); some files derive from MAME (BSD-3-Clause, NOTICE.md).
Street Fighter and Capcom are trademarks of Capcom; this project is not affiliated with or endorsed by Capcom.
