#!/usr/bin/env python3
"""Apply the handheld-only changes to copies of pinned NetHack 3.6.7 sources."""
import sys
from pathlib import Path

root, build = map(Path, sys.argv[1:])
upstream = root / ".build/NetHack-NetHack-3.6.7_Released"
sources = (root / ".build/arm-pico/sources.cmake").read_text()


def patch(relative, replacements):
    global sources
    original = upstream / relative
    source = original.read_text()
    for old, new in replacements:
        if source.count(old) != 1:
            raise SystemExit(f"Cannot apply expected PicoCalc change to {relative}: {old!r}")
        source = source.replace(old, new)
    if sources.count(f'"{original}"') != 1:
        raise SystemExit(f"Cannot find {relative} in the NetHack object list")
    patched = build / f"pico-{original.name}"
    if not patched.exists() or patched.read_text() != source:
        patched.write_text(source)
    sources = sources.replace(f'"{original}"', f'"{patched}"')


gameover = "    program_state.gameover = 1;\n"
patch("src/end.c", [
    (gameover, gameover + """
    /* PicoCalc port, 2026-12-05: discard a retained save on confirmed death. */
    if (how >= DIED && how <= GENOCIDED) {
        extern void pico_remove_dead_save(const char *);
        pico_remove_dead_save(SAVEF);
    }
"""),
])

patch("win/tty/wintty.c", [
    ('''        if (LI < 1 + ROWNO + iflags.wc2_statuslines) {
            setclipped();
            tty_cliparound(u.ux, u.uy);
''', '''        /* PicoCalc port, 2026-12-06: status reflow must not disable
           horizontal clipping or move the viewport back to the left. */
        if (CO < COLNO || LI < 1 + ROWNO + iflags.wc2_statuslines) {
            int previous_clipx = clipx;
            setclipped();
            clipx = min(previous_clipx, max(0, COLNO - CO));
            clipxmax = clipx + CO;
            tty_cliparound(u.ux, u.uy);
'''),
    ("""    { BL_TITLE, BL_STR, BL_DX, BL_CO, BL_IN, BL_WI, BL_CH,
      BL_SCORE, BL_FLUSH, blPAD, blPAD, blPAD, blPAD, blPAD, blPAD },""",
     """    { BL_STR, BL_DX, BL_CO, BL_IN, BL_WI, BL_CH,
      BL_SCORE, BL_FLUSH, blPAD, blPAD, blPAD, blPAD, blPAD, blPAD, blPAD },"""),
    ("""    { BL_LEVELDESC, BL_TIME, BL_CONDITION, BL_FLUSH, blPAD, blPAD,
      blPAD, blPAD, blPAD, blPAD, blPAD, blPAD, blPAD, blPAD, blPAD }""",
     """    { BL_TITLE, BL_LEVELDESC, BL_TIME, BL_CONDITION, BL_FLUSH, blPAD,
      blPAD, blPAD, blPAD, blPAD, blPAD, blPAD, blPAD, blPAD, blPAD }"""),
    ("""        Sprintf(status_vals[fldidx], fmt, text);""",
     """        if (fldidx == BL_LEVELDESC && iflags.wc2_statuslines == 3)
            fmt = " %s";
        Sprintf(status_vals[fldidx], fmt, text);"""),
    ('''    case BL_TITLE:
        /* when hitpointbar is enabled, rendering will enforce a length
           of 30 on title, padding with spaces or truncating if necessary */
        if (iflags.wc2_hitpointbar)
            tty_status[NOW][fldidx].lth = 30 + 2; /* '[' and ']' */
''', '''    case BL_TITLE:
        /* PicoCalc port, 2026-12-06: reserve space for all attributes
           only for the optional two-row narrow layout. */
        if (iflags.wc2_statuslines == 3) {
            char *title = status_vals[BL_TITLE];
            int limit = CO - (iflags.wc2_hitpointbar ? 3 : 1);
            (void) trimspaces(title);
            if ((int) strlen(title) > limit)
                title[limit] = 0;
            tty_status[NOW][fldidx].lth = strlen(title);
        } else if (CO < COLNO) {
            char rank[11];
            char *title = status_vals[BL_TITLE];
            const char *separator = strstr(title, " the ");
            if (separator)
                title = (char *)separator + 5;
            Sprintf(rank, "%.10s", title);
            (void) trimspaces(rank);
            Strcpy(status_vals[BL_TITLE], rank);
            tty_status[NOW][fldidx].lth = strlen(rank);
        }
        if (iflags.wc2_hitpointbar)
            tty_status[NOW][fldidx].lth = (iflags.wc2_statuslines == 3
                ? strlen(status_vals[BL_TITLE]) : (CO < COLNO ? 10 : 30)) + 2;
'''),
    ('''                    /* force exactly 30 characters, padded with spaces
                       if shorter or truncated if longer */
                    if (strlen(text) != 30) {
                        Sprintf(bar, "%-30.30s", text);''',
     '''                    int title_width = iflags.wc2_statuslines == 3
                                      ? (int) strlen(text) : (CO < COLNO ? 10 : 30);
                    if (strlen(text) != (size_t)title_width) {
                        Sprintf(bar, "%-*.*s", title_width, title_width, text);'''),
    ("""        Strcpy(buf, (lvl == 0) ? "Dlvl" : "Dl");""",
     """        Sprintf(buf, "%s%s", iflags.wc2_statuslines == 3 ? " " : "",
                lvl == 0 ? "Dlvl" : "Dl");"""),
    ('''                    bar_len = (int) strlen(bar); /* always 30 */''',
     '''                    bar_len = (int) strlen(bar);'''),
])

patch("src/botl.c", [
    ("    if (i > 30) {", "    if (iflags.wc2_statuslines != 3 && i > 30) {"),
    ('    Sprintf(blstats[idx][BL_TITLE].val, "%-30s", buf);',
     '    Sprintf(blstats[idx][BL_TITLE].val, iflags.wc2_statuslines == 3 ? "%s" : "%-30s", buf);'),
    ("(fld == BL_TITLE && iflags.wc2_hitpointbar) ?",
     "(fld == BL_TITLE && iflags.wc2_hitpointbar && iflags.wc2_statuslines != 3) ?"),
])

storage_header = '#include "hack.h"\n#include "game_storage.h"'
patch("src/files.c", [
    ('#include "hack.h"', storage_header),
    ('    Sprintf(SAVEF, "save/%d%s", (int) getuid(), plname);',
     """    /* Display names are saved in the header, not used as slot IDs. */
    Strcpy(SAVEF, wizard ? "save/" GAME_WIZARD_SAVE : "save/" GAME_REGULAR_SAVE);"""),
])

patch("sys/unix/unixunix.c", [
    ('#include "hack.h" /* mainly for index() which depends on BSD */',
     '#include "hack.h" /* mainly for index() which depends on BSD */\n'
     '#include "game_storage.h"'),
    ('        Sprintf(lock, "%u%s", (unsigned) getuid(), plname);',
     '        Strcpy(lock, wizard ? GAME_WIZARD_SAVE : GAME_REGULAR_SAVE);'),
    ("    if (date - buf.st_mtime < 3L * 24L * 60L * 60L) {",
     """    /* PicoCalc port, 2026-12-06: missing stat time isn't evidence
       of an old game. Ask before discarding an interrupted run. */
    if (!buf.st_mtime || date - buf.st_mtime < 3L * 24L * 60L * 60L) {"""),
    ("""        if (c == 'y' || c == 'Y') {
            if (eraseoldlocks()) {""",
     """        if (c == 'y' || c == 'Y') {
            extern void panel_flush(void);
            raw_print("Clearing interrupted game...");
            panel_flush();
            if (eraseoldlocks()) {"""),
])

patch("src/options.c", [
    ("""initoptions_finish()
{
    nhsym sym = 0;
""", """initoptions_finish()
{
    nhsym sym = 0;
    /* PicoCalc port, 2026-12-06: defaults precede the per-slot rc file. */
    extern void pico_default_options(void);
    pico_default_options();
"""),
])

(build / "sources.cmake").write_text(sources)
