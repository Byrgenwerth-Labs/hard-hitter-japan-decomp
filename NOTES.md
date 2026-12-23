# Hard Hitter, Japan (SLPS-20098, May 2001)

The first game of the series. All 1,478 functions have the original's bytes, and `rules` has no [match] finding.

## Compared with Hard Hitter 2, Japan (December 2001)

1,335 functions are in both, 943 of them at the same size. 143 are only here.

- **Characters:** eight, and the one that the player makes (`chara_no` 8). Hard Hitter 2 has fifteen.
- **The computer's levels** go from 0 to 4, there from 0 to 8. The scores in `ai/` have fewer terms, and there is no team AI.
- **Main menu:** training, the arcade mode, a single match, options. No world tour, no mini games, no music mode, no recorded rallies in the demo.
- **Menus:** made with `layobj/` (parts with key frames, `Layobj_...`) in place of `layout/`.
- **Courts:** `cort/cort.c` keeps the court's type and has tables for bounce, slip and walls by type; the later game has a `Cort` structure.
- **Not there yet:** `game_bne.c`, `game_boy.c`, `game_cm2.c`, `game_dat.c`, `game_mn2.c`, `game_mn3.c`, `game_msc.c`, `game_msg.c`, `game_rpl.c`, `game_sht.c`, `game_trn.c`,
  `game_tst.c`, `game_wt.c` and the Japanese font in `kanji/`. What existed of them stands in `game_anm.c`, `game_drw.c`, `game_lcl.c` and `game_mnu.c`.
- **Phases:** 36, in the table `game_func_tbl` of game/game.c.

## Revealed

- Four calls have no prototype in the original, so a float travels as a double: UTL_Adj180, game_AnimGetRotation, game_AnimGetDirect, Magvec_RotateY. They have an
  exception to rule R25 with the evidence.
- `voBufIncCount` switches the interrupts off and on by hand, where the later games call Sony's functions. The two macros for it, `DISABLE_INTERRUPTS`
  and `ENABLE_INTERRUPTS` in include/library.h, have names of ours.

## Not checked

- The game was not run. What the comments say about screens and rules comes from reading the code.
