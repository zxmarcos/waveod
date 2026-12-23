#include "fw/catalog.h"
#include "engine/blocks.h"
#include "fw/flash_map.h"
#include "fw/ir2k_format.h"
#include "fw/wv_library.h"
#include "fw/ir_fs.h"
#include "fw/tcap_store.h"
#include "nam/capture.h"
#include "sdk/wvfx.h"
#include "ui/i18n.h"
#include "platform/flash.h"
#include <string.h>

_Static_assert(IR_TCAP_COUNT == TCAP_SLOTS, "the Clone menu lists exactly the tone capture bank's slots");

int catalog_open(struct catalog *c)
{
    memset(c, 0, sizeof *c);
    int err = lib_open(&c->lib, flash_ptr(FLASH_LIBRARY, 0x18), FLASH_LIBRARY_MAX);
    if (err == 0 && !flash_ptr(FLASH_LIBRARY, c->lib.size))
        err = -1;
    ir_dir_open(&c->irs);           /* optional: without it the IR menus are just empty */
    wvlib_open(&c->wvl);            /* optional too */
    tcap_open();                    /* the tone capture bank: its slots and the loopback calibration */
    return err;
}

int catalog_reopen_wvlib(struct catalog *c)
{
    return wvlib_open(&c->wvl);
}

int catalog_is_special(int menu)
{
    return menu == MENU_CAB || menu == MENU_IR || menu == MENU_CLONE;
}

/* directory index of item `index` of a special menu */
static int dir_index(const struct catalog *c, int menu, int index)
{
    switch (menu) {
    case MENU_CAB:   return index < ir_cab_count(&c->irs) ? index : -1;
    case MENU_IR:    return index < IR_USER_COUNT ? IR_DIR_USER_FIRST(&c->irs) + index : -1;
    case MENU_CLONE: return index < IR_CLONE_COUNT ? IR_DIR_CLONE_FIRST(&c->irs) + index : -1;
    default:         return -1;
    }
}

/* The tone capture in bank slot `tcap`: the id of the Clone item that lists it, and its name or a "TCAP n" when the
   header has none (or the slot is empty: the item still names a slot of the bank). */
static int tcap_entry(int tcap, uint32_t *id, char name[IR_FS_NAME_LEN + 1])
{
    if (tcap < 0 || tcap >= IR_TCAP_COUNT)
        return -1;
    if (id)
        *id = IR_TCAP_ID(tcap);
    if (name && (tcap_name(tcap, name) != 0 || !name[0])) {
        static const char base[] = "TCAP ";
        memcpy(name, base, sizeof base - 1);
        int n = tcap + 1, k = sizeof base - 1;
        if (n >= 10)
            name[k++] = (char)('0' + n / 10);
        name[k++] = (char)('0' + n % 10);
        name[k] = 0;
    }
    return 0;
}

/* id and directory name of item `index` of a special menu: its IR directory entry, or for a Clone slot past the
   directory's (fw/ir_store.h IR_CLONE_SLOTS) the Clone entries' ids and names continued ("Clone 11" ...), or, past
   those, the tone capture bank's slots (fw/tcap_store.h) */
static int special_entry(const struct catalog *c, int menu, int index, uint32_t *id,
                         char name[IR_FS_NAME_LEN + 1])
{
    if (menu == MENU_CLONE && index >= IR_CLONE_SLOTS)
        return tcap_entry(index - IR_CLONE_SLOTS, id, name);
    if (menu != MENU_CLONE || index < IR_CLONE_COUNT)
        return ir_dir_entry(&c->irs, dir_index(c, menu, index), id, name);
    if (id)
        *id = IR_CLONE_ID(index);
    if (name) {
        static const char base[] = "Clone ";
        memcpy(name, base, sizeof base - 1);
        int n = index + 1, k = sizeof base - 1;
        if (n >= 10)
            name[k++] = (char)('0' + n / 10);
        name[k++] = (char)('0' + n % 10);
        name[k] = 0;
    }
    return 0;
}

/* Module k of waveod's library is one the firmware already has (an entry of the effect library with its id, which
   the update file brings: tools/portfw.py, or a built-in): it is not listed again, the firmware's copy plays. */
static int wv_shadowed(const struct catalog *c, int menu, int k)
{
    struct lib_entry e;
    return lib_entry(&c->wvl, menu, k, &e) == 0 &&
           (lib_find(&c->lib, menu, e.id) >= 0 || blocks_find(menu, e.id) >= 0);
}

/* the modules of waveod's library listed in menu */
static int wv_listed(const struct catalog *c, int menu)
{
    int n = 0, total = lib_count(&c->wvl, menu);
    for (int k = 0; k < total; k++)
        n += !wv_shadowed(c, menu, k);
    return n;
}

/* the library index of listed module i, -1 */
static int wv_index(const struct catalog *c, int menu, int i)
{
    int total = lib_count(&c->wvl, menu);
    for (int k = 0; k < total; k++)
        if (!wv_shadowed(c, menu, k) && i-- == 0)
            return k;
    return -1;
}

int catalog_count(const struct catalog *c, int menu)
{
    if (!catalog_is_special(menu))
        return menu >= 0 && menu < c->lib.menus ?
               lib_count(&c->lib, menu) + blocks_count(menu) + wv_listed(c, menu) : 0;
    if (lib_count(&c->lib, menu) < 1 || !c->irs.base)
        return 0;
    switch (menu) {
    case MENU_CAB: return ir_cab_count(&c->irs);
    case MENU_IR:  return IR_USER_COUNT;
    default:       return IR_CLONE_SLOTS + IR_TCAP_COUNT;
    }
}

int catalog_item(const struct catalog *c, int menu, int index, struct catalog_item *out)
{
    memset(out, 0, sizeof *out);
    if (index == CATALOG_MISSING && menu >= 0 && menu < c->lib.menus) {
        out->engine.link_id = -1;
        out->engine.name = out->engine.category = "";
        strncpy(out->name, T(MSG_COMMON_MISSING), sizeof out->name - 1);   /* AUSENTE / MISSING */
        return 0;
    }
    if (index < 0 || index >= catalog_count(c, menu))
        return -1;
    if (!catalog_is_special(menu)) {
        int n = lib_count(&c->lib, menu), b = blocks_count(menu);
        if (index >= n + b) {                       /* a module of waveod's library */
            if (lib_entry(&c->wvl, menu, wv_index(c, menu, index - n - b), &out->engine) != 0)
                return -1;
            out->id = out->engine.id;
            out->nparams = out->engine.nparams;
            strncpy(out->name, out->engine.name, sizeof out->name - 1);
            return 0;
        }
        if (index >= n) {                           /* a built-in block */
            const struct wvfx_desc *d = blocks_at(menu, index - n);
            if (!d)
                return -1;
            out->block = d;
            out->id = out->engine.id = d->id;
            out->engine.link_id = -1;
            out->engine.name = d->name;
            out->engine.category = d->category;
            out->nparams = d->nparams;
            strncpy(out->name, d->name, sizeof out->name - 1);
            return 0;
        }
        if (lib_entry(&c->lib, menu, index, &out->engine) != 0)
            return -1;
        out->id = out->engine.id;
        out->block = blocks_replacement(menu);      /* waveod's code in place of the original's module */
        out->nparams = out->engine.nparams + (out->block ? out->block->nparams : 0);
        strncpy(out->name, out->engine.name, sizeof out->name - 1);
        return 0;
    }
    if (lib_entry(&c->lib, menu, 0, &out->engine) != 0)
        return -1;
    char name[IR_FS_NAME_LEN + 1];
    if (special_entry(c, menu, index, &out->id, name) != 0)
        return -1;
    char stored[IR_FS_NAME_LEN + 1];                /* the name a user IR / capture was stored with, if any */
    if (menu != MENU_CAB && index < IR_CLONE_SLOTS &&
        ir_fs_name(menu == MENU_CLONE, index, stored) == 0 && stored[0])
        memcpy(name, stored, sizeof stored);
    strncpy(out->name, name, sizeof out->name - 1);
    if (menu == MENU_CLONE) {                       /* the engine follows the slot's data: TCAP, NAM or the original's */
        uint32_t off = catalog_data(c, menu, index);   /* the bank's records too: tcap_data_off, 0 when empty */
        out->block = off ? blocks_clone_engine(flash_ptr(off, IRFS_CLONE_DATA), IRFS_CLONE_DATA) : 0;
    } else {
        out->block = blocks_engine(menu, 0);
    }
    out->nparams = out->engine.nparams + (out->block ? out->block->nparams : 0);
    return 0;
}

int catalog_param(const struct catalog_item *item, int k, struct lib_param *out)
{
    if (k < 0 || k >= item->nparams)
        return -1;
    if (k < item->engine.nparams)
        return lib_param(&item->engine, k, out);
    return blocks_param(item->block, k - item->engine.nparams, out);
}

static int find_item(const struct catalog *c, int menu, uint32_t id)
{
    if (!catalog_is_special(menu)) {
        int i = lib_find(&c->lib, menu, id);
        if (i < 0 && (i = blocks_find(menu, id)) >= 0)
            i += lib_count(&c->lib, menu);
        if (i < 0 && (i = lib_find(&c->wvl, menu, id)) >= 0) {   /* not shadowed: found above otherwise */
            int k = i;
            for (int j = 0; j < k; j++)
                i -= wv_shadowed(c, menu, j);
            i += lib_count(&c->lib, menu) + blocks_count(menu);
        }
        return i;
    }
    int n = catalog_count(c, menu);
    for (int i = 0; i < n; i++) {
        uint32_t item_id;
        if (special_entry(c, menu, i, &item_id, 0) != 0 || item_id != id)
            continue;
        if (menu == MENU_CLONE && i >= IR_CLONE_SLOTS && tcap_get(i - IR_CLONE_SLOTS, 0, 0) != 0)
            continue;                       /* an empty or damaged capture is no match: the preset passes the signal */
        return i;
    }
    return -1;
}

enum resolve_result catalog_resolve(const struct catalog *c, int *menu_io, uint32_t id, int *index)
{
    int menu = *menu_io;
    if (menu < 0 || menu >= c->lib.menus)
        return RESOLVE_INVALID;
    if (menu == MENU_EQ && LIB_IS_OLD_ROUTING(id)) {    /* no longer run, even from a library that has them */
        *index = CATALOG_MISSING;
        return RESOLVE_MISSING;
    }
    int i = find_item(c, menu, id);
    if (i >= 0) {
        *index = i;
        return RESOLVE_EXACT;
    }
    if (menu + 1 < c->lib.menus && (i = find_item(c, menu + 1, id)) >= 0) {
        *menu_io = menu + 1;
        *index = i;
        return RESOLVE_EXACT;
    }
    if (id >= IR_TCAP_ID(0) && id < IR_TCAP_ID(IR_TCAP_COUNT)) {   /* the capture is gone: pass the signal */
        *index = CATALOG_MISSING;
        return RESOLVE_MISSING;
    }
    if (WVFX_IS_ID(id) && !catalog_is_special(menu)) {   /* waveod's, not installed here: kept as it is */
        *index = CATALOG_MISSING;
        return RESOLVE_MISSING;
    }
    if (catalog_count(c, menu) < 1)
        return RESOLVE_INVALID;
    *index = 0;
    return RESOLVE_FALLBACK;
}

enum clone_kind catalog_clone_kind(const struct catalog *c, int index)
{
    if (index >= IR_CLONE_SLOTS)                    /* one of the tone captures (fw/tcap_store.h) */
        return tcap_get(index - IR_CLONE_SLOTS, 0, 0) == 0 ? CLONE_TCAP : CLONE_ORIGINAL;
    uint32_t off = catalog_data(c, MENU_CLONE, index);
    const void *p = off ? flash_ptr(off, IRFS_CLONE_DATA) : 0;
    if (ir2k_is(p, IRFS_CLONE_DATA))
        return CLONE_IR2K;
    if (!nam_capture_is(p, IRFS_CLONE_DATA))
        return CLONE_ORIGINAL;
    return nam_capture_resampled(p) ? CLONE_NAM_48K : CLONE_NAM;
}

uint32_t catalog_data(const struct catalog *c, int menu, int index)
{
    switch (menu) {
    case MENU_CAB:   return ir_cab_data(&c->irs, index);
    case MENU_IR:    return ir_user_data(index);
    case MENU_CLONE: return index < IR_CLONE_SLOTS ? ir_clone_data(&c->irs, index)
                                                  : tcap_data_off(index - IR_CLONE_SLOTS);
    default:         return 0;
    }
}
