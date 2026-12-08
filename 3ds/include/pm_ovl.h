/* BEHAVFIX: the N64 copies a code overlay from the ROM on each load, so the static data of the overlay is new again. The
 * overlays are linked in here: pm_ovl.c gives the statics that change their initial value again at the same load points.
 * The rows are 3ds/ovl_restore.txt, the table is in the generated map_restore_table.c (tools/gen_map_restore.py). */
#ifndef PM_OVL_H
#define PM_OVL_H
typedef struct PmOvlRst {
    unsigned tag;            /* ROM_START of the overlay (stub_include/ovl_tags.h) */
    unsigned char *d0, *d1;  /* .data of the overlay that changes: a part of pm_ovl_data0..pm_ovl_data1 */
    unsigned char *b0, *b1;  /* statics of the overlay whose initial value is zero */
} PmOvlRst;
extern const PmOvlRst pm_ovl_rst[];
extern const int pm_ovl_rst_n;
extern unsigned char* const pm_ovl_data0;
extern unsigned char* const pm_ovl_data1;
/* Called for each ROM range that the game loads. */
void pm_ovl_load(const void* romStart, const void* romEnd);
#endif
