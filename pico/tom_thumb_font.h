/**
** The original 3x5 font is licensed under the 3-clause BSD license:
**
** Copyright 1999 Brian J. Swetland
** Copyright 1999 Vassilii Khachaturov
** Portions (of vt100.c/vt100.h) copyright Dan Marks
**
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions, and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions, and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the authors may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**
** Modifications to Tom Thumb for improved readability are from Robey Pointer,
** see:
** http://robey.lag.net/2010/01/23/tiny-monospace-font.html
**
** The original author does not have any objection to relicensing of Robey
** Pointer's modifications (in this file) in a more permissive license.  See
** the discussion at the above blog, and also here:
** http://opengameart.org/forumtopic/how-to-submit-art-using-the-3-clause-bsd-license
**
** Feb 21, 2016: Conversion from Linux BDF --> Adafruit GFX font,
** with the help of this Python script:
** https://gist.github.com/skelliam/322d421f028545f16f6d
** William Skellenger (williamj@skellenger.net)
** Twitter: @skelliam
**
** Jan 09, 2020: Bitmaps now compressed, to fix the bounding box problem,
** because non-compressed the calculated text width were wrong.
** Andreas Merkle (web@blue-andi.de)
*/

/* Printable ASCII converted to fixed 4x6 cells from Adafruit GFX TomThumb. */
static const uint32_t ascii_glyphs[95] = {
    0x000000, /* space */
    0x020222, /* exclam */
    0x000055, /* quotedbl */
    0x057575, /* numbersign */
    0x023636, /* dollar */
    0x041241, /* percent */
    0x065733, /* ampersand */
    0x000022, /* quotesingle */
    0x021112, /* parenleft */
    0x012221, /* parenright */
    0x000525, /* asterisk */
    0x002720, /* plus */
    0x012000, /* comma */
    0x000700, /* hyphen */
    0x020000, /* period */
    0x011244, /* slash */
    0x035556, /* zero */
    0x022232, /* one */
    0x071243, /* two */
    0x034243, /* three */
    0x044755, /* four */
    0x034317, /* five */
    0x075716, /* six */
    0x011247, /* seven */
    0x075757, /* eight */
    0x034757, /* nine */
    0x002020, /* colon */
    0x012020, /* semicolon */
    0x042124, /* less */
    0x007070, /* equal */
    0x012421, /* greater */
    0x020247, /* question */
    0x061752, /* at */
    0x055752, /* A */
    0x035353, /* B */
    0x061116, /* C */
    0x035553, /* D */
    0x071717, /* E */
    0x011717, /* F */
    0x065716, /* G */
    0x055755, /* H */
    0x072227, /* I */
    0x025444, /* J */
    0x055355, /* K */
    0x071111, /* L */
    0x055775, /* M */
    0x057775, /* N */
    0x025552, /* O */
    0x011353, /* P */
    0x067552, /* Q */
    0x053753, /* R */
    0x034216, /* S */
    0x022227, /* T */
    0x065555, /* U */
    0x022555, /* V */
    0x057755, /* W */
    0x055255, /* X */
    0x022255, /* Y */
    0x071247, /* Z */
    0x071117, /* bracketleft */
    0x004210, /* backslash */
    0x074447, /* bracketright */
    0x000052, /* asciicircum */
    0x070000, /* underscore */
    0x000021, /* grave */
    0x075630, /* a */
    0x035531, /* b */
    0x061160, /* c */
    0x065564, /* d */
    0x063560, /* e */
    0x022724, /* f */
    0x247560, /* g */
    0x055531, /* h */
    0x022202, /* i */
    0x254404, /* j */
    0x053351, /* k */
    0x072223, /* l */
    0x057770, /* m */
    0x055530, /* n */
    0x025520, /* o */
    0x135530, /* p */
    0x465560, /* q */
    0x011160, /* r */
    0x036360, /* s */
    0x062272, /* t */
    0x065550, /* u */
    0x027550, /* v */
    0x077750, /* w */
    0x052250, /* x */
    0x246550, /* y */
    0x073670, /* z */
    0x062126, /* braceleft */
    0x022022, /* bar */
    0x032423, /* braceright */
    0x000036, /* asciitilde */
};
