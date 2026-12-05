#include <stddef.h>
#include <stdint.h>

#include "hack.h"
#include "dgn_file.h"
#include "qtext.h"

#ifdef SCR_MAIL
#error The Pico build must use generated object and monster IDs from a NOMAIL generator.
#endif

/* Little-endian numeric signature of the audited native-width records. */
__attribute__((used, section(".data_abi")))
const uint32_t data_abi[] = {
    sizeof(short), sizeof(int), sizeof(long),
    sizeof(struct version_info), offsetof(struct version_info, struct_sizes2),
    sizeof(struct tmpdungeon), offsetof(struct tmpdungeon, entry_lev),
    sizeof(struct tmplevel), offsetof(struct tmplevel, boneschar),
    sizeof(struct tmpbranch), offsetof(struct tmpbranch, up),
    sizeof(struct qtmsg), offsetof(struct qtmsg, offset),
    sizeof(struct context_info), sizeof(struct obj), sizeof(struct monst),
    sizeof(struct you), sizeof(struct flag),
    NUM_OBJECTS, NUMMONS,
};
