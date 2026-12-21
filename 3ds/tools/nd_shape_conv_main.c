/* nd_shape_conv_main.c: host command line of the shape converter (ASSETS S5: the converter itself is the library 3ds/src/nd_shape_conv.c).
 *
 * Usage: nd_shape_conv <asset_base> <out_dir> [bin]
 *   default: reads <asset_base>/ver/us/baserom.z64
 *   bin: reads <asset_base>/assets/us/mapfs/geom/*_shape.bin instead of the ROM
 * Prints "shapeconv maps N bytes B reloc R nop P dlc sections S bytes D" and "dlc lists ..." on success. */
#include <stdio.h>
#include <string.h>
#include "nd_shape_conv.h"

int main(int argc, char** argv) {
    char rom[4096];
    char geom[4096];
    NdShapeConvStats st;
    const int bin = argc == 4 && strcmp(argv[3], "bin") == 0;
    if (argc != 3 && !bin) {
        fprintf(stderr, "usage: nd_shape_conv <asset_base> <out_dir> [bin]\n  bin: read <asset_base>/assets/us/mapfs/geom/*_shape.bin instead of the ROM\n");
        return 2;
    }
    memset(&st, 0, sizeof st);
    snprintf(rom, sizeof rom, "%s/ver/us/baserom.z64", argv[1]);
    if (bin) {
        snprintf(geom, sizeof geom, "%s/assets/us/mapfs/geom", argv[1]);
        st.bin_dir = geom;
    }
    if (nd_shape_conv_run(rom, argv[2], &st) != 0) return 1;
    printf("shapeconv maps %u bytes %u reloc %u nop %u dlc sections %u bytes %u\n", st.maps, st.bytes, st.reloc, st.nop, st.dlc_secs, st.dlc_bytes);
    printf("dlc lists %u sections %u refused %u missing %u fullbad %u maxkb %u maxlists %u\n", st.dlc_lists, st.dlc_secs, st.dlc_refused, st.dlc_missing, st.dlc_fullbad, (st.dlc_maxb + 1023u) >> 10, st.dlc_maxl);
    return 0;
}
