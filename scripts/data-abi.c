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

/* Saves are compared only between ARM targets, not against Linux. This
 * sample of serialized layouts is not a substitute for cross-board restore. */
__attribute__((used, section(".save_abi")))
const uint32_t save_abi[] = {
    sizeof(void *), sizeof(time_t),
    sizeof(struct context_info), sizeof(struct obj), sizeof(struct monst),
    sizeof(struct you), sizeof(struct flag), sizeof(struct savefile_info),
    offsetof(struct obj, oextra), offsetof(struct monst, mextra),
    sizeof(struct rm), sizeof(stairway), sizeof(dest_area),
};
