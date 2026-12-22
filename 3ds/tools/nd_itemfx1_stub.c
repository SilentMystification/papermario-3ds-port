/* nd_itemfx1_stub.c: stand-ins for nd_itemfx1_test.c. The link has nd_geom.c only and ignores every other symbol, so each one that the
 * vertex load and triangle path of nd_geom.c reads is defined here (types are not shared with the headers: sizes only). */
#include <stdint.h>
#define BUF(x) char x[8192] __attribute__((aligned(16)))
BUF(combined); BUF(combined_k); BUF(cur_plan); BUF(gm_tab); BUF(gp_acc); BUF(gp_last); BUF(nd_bsrc); BUF(nd_tgt); BUF(nd_txw); BUF(nd_proj_wn);
BUF(pm_cnt_all); BUF(pm_ph_cnt); BUF(dual_f); BUF(dlc_c); BUF(gs_buf);
BUF(gp_ntri); BUF(nd_ls_on); BUF(nd_ls_ord); BUF(plan_active); BUF(pm_cpu_cull); BUF(pm_dbg_gen); BUF(pm_gv_rejm); BUF(pm_interp_repl); BUF(pm_tw_on);
BUF(pm_walk_dbg); BUF(pm_cnt_on); BUF(pm_ph_on); BUF(pm_ph_cen); BUF(nd_dq_on); BUF(nd_snap_arm); BUF(fogmix_on); BUF(t1fold_n); BUF(gv_vc_vbase);
BUF(pm_gbi_cur_op); BUF(zcol); BUF(dlc_dirty);
void* nd_gs = gs_buf; void* nd_ap = gs_buf;
int is_host(uint32_t a) { (void)a; return 1; }
void* ptr_of(uint32_t w) { return (void*)(uintptr_t)w; }
unsigned gv_matrix_id(int lit) { (void)lit; return 0xffffu; }
int pm_gpu_gv_room(unsigned n) { (void)n; return 1; }
int pm_debug_has(const char* w) { (void)w; return 0; }
unsigned pm_ticks(void) { return 0; }
void nd_img_check(void) {}
void pm_log_d(const char* f, ...) { (void)f; }
