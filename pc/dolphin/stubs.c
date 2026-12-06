/* Written by tools/pc_stubs.py. Functions stop the program with their name. */

/* Data */
long Esp[0x400];
long Esp_dat_buf[0x400];
long Game[0x400];
long Moji[0x400];
long Rdt_read_flg[0x400];
long Snd_out_mode[0x400];
long St[0x400];
long pCtcb[0x400];

void pc_stub(const char *name);

void Adt_unpack_mem(void) { pc_stub("Adt_unpack_mem"); }
void Ambient_scale_set(void) { pc_stub("Ambient_scale_set"); }
void Bg_draw_task(void) { pc_stub("Bg_draw_task"); }
void Bg_read_err_ck(void) { pc_stub("Bg_read_err_ck"); }
void Camera_fov_set(void) { pc_stub("Camera_fov_set"); }
void Camera_persp_task_set(void) { pc_stub("Camera_persp_task_set"); }
void Camera_pos_set(void) { pc_stub("Camera_pos_set"); }
void Card_boot_ck(void) { pc_stub("Card_boot_ck"); }
void Ccut_serach(void) { pc_stub("Ccut_serach"); }
void Config_chg_hook(void) { pc_stub("Config_chg_hook"); }
void DVDOpenDir(void) { pc_stub("DVDOpenDir"); }
void DVDReadDir(void) { pc_stub("DVDReadDir"); }
void D_put_cam_ofs_all(void) { pc_stub("D_put_cam_ofs_all"); }
void D_put_spr_alpha_set(void) { pc_stub("D_put_spr_alpha_set"); }
void D_put_spr_clut_set(void) { pc_stub("D_put_spr_clut_set"); }
void D_put_spr_end(void) { pc_stub("D_put_spr_end"); }
void D_put_spr_flg_on(void) { pc_stub("D_put_spr_flg_on"); }
void D_put_spr_mode_set(void) { pc_stub("D_put_spr_mode_set"); }
void D_put_spr_pos_set(void) { pc_stub("D_put_spr_pos_set"); }
void D_put_spr_rgb_set(void) { pc_stub("D_put_spr_rgb_set"); }
void D_put_spr_rgba_set(void) { pc_stub("D_put_spr_rgba_set"); }
void D_put_spr_size_set(void) { pc_stub("D_put_spr_size_set"); }
void D_put_spr_start(void) { pc_stub("D_put_spr_start"); }
void D_put_spr_texobj_set(void) { pc_stub("D_put_spr_texobj_set"); }
void D_put_spr_uv_set(void) { pc_stub("D_put_spr_uv_set"); }
void D_put_text_blend_set(void) { pc_stub("D_put_text_blend_set"); }
void D_put_text_rgb_set(void) { pc_stub("D_put_text_rgb_set"); }
void Dbg_menu_init_task(void) { pc_stub("Dbg_menu_init_task"); }
void Draw_wait_set(void) { pc_stub("Draw_wait_set"); }
void Efb_draw_task(void) { pc_stub("Efb_draw_task"); }
void Floor_draw_task(void) { pc_stub("Floor_draw_task"); }
void Game_reset(void) { pc_stub("Game_reset"); }
void Gxt_tlut_move(void) { pc_stub("Gxt_tlut_move"); }
void InitGeom(void) { pc_stub("InitGeom"); }
void Init_scheduler(void) { pc_stub("Init_scheduler"); }
void Joint_trans2(void) { pc_stub("Joint_trans2"); }
void Kage_work9_sort(void) { pc_stub("Kage_work9_sort"); }
void Kage_work_sort(void) { pc_stub("Kage_work_sort"); }
void Memclr(void) { pc_stub("Memclr"); }
void Mess_print(void) { pc_stub("Mess_print"); }
void Mirror_draw_task(void) { pc_stub("Mirror_draw_task"); }
void Mirror_trans(void) { pc_stub("Mirror_trans"); }
void Model_draw_late_task(void) { pc_stub("Model_draw_late_task"); }
void Model_draw_task(void) { pc_stub("Model_draw_task"); }
void Moji_init(void) { pc_stub("Moji_init"); }
void Moji_mode_init(void) { pc_stub("Moji_mode_init"); }
void Moji_trans_main(void) { pc_stub("Moji_trans_main"); }
void Movie_task(void) { pc_stub("Movie_task"); }
void OSGetFontTexel(void) { pc_stub("OSGetFontTexel"); }
void OSGetStackPointer(void) { pc_stub("OSGetStackPointer"); }
void OSLoadFont(void) { pc_stub("OSLoadFont"); }
void OSTicksToCalendarTime(void) { pc_stub("OSTicksToCalendarTime"); }
void Om_trans(void) { pc_stub("Om_trans"); }
void Pad_rep_set(void) { pc_stub("Pad_rep_set"); }
void Pad_set(void) { pc_stub("Pad_set"); }
void Print14(void) { pc_stub("Print14"); }
void Psp_set(void) { pc_stub("Psp_set"); }
void Psp_trans(void) { pc_stub("Psp_trans"); }
void RotMatrix(void) { pc_stub("RotMatrix"); }
void Rumble_pulse(void) { pc_stub("Rumble_pulse"); }
void Rumble_set(void) { pc_stub("Rumble_set"); }
void Scheduler(void) { pc_stub("Scheduler"); }
void SetGeomOffset(void) { pc_stub("SetGeomOffset"); }
void SetGeomScreen(void) { pc_stub("SetGeomScreen"); }
void SetTransMatrix(void) { pc_stub("SetTransMatrix"); }
void Set_view(void) { pc_stub("Set_view"); }
void Shi_exit(void) { pc_stub("Shi_exit"); }
void Shi_init(void) { pc_stub("Shi_init"); }
void Snd_bgm_fade_ON(void) { pc_stub("Snd_bgm_fade_ON"); }
void Snd_bgm_pause(void) { pc_stub("Snd_bgm_pause"); }
void Snd_bgm_queue_flush(void) { pc_stub("Snd_bgm_queue_flush"); }
void Snd_pause(void) { pc_stub("Snd_pause"); }
void Snd_se_call(void) { pc_stub("Snd_se_call"); }
void Snd_sys_stereo(void) { pc_stub("Snd_sys_stereo"); }
void Sound_mode_set(void) { pc_stub("Sound_mode_set"); }
void Spr_bg_req(void) { pc_stub("Spr_bg_req"); }
void Spr_bg_scrl_req(void) { pc_stub("Spr_bg_scrl_req"); }
void Spr_bg_tex_free(void) { pc_stub("Spr_bg_tex_free"); }
void Spr_esp_3d_put(void) { pc_stub("Spr_esp_3d_put"); }
void Spr_esp_put(void) { pc_stub("Spr_esp_put"); }
void Spr_esp_put2(void) { pc_stub("Spr_esp_put2"); }
void Spr_fade_put(void) { pc_stub("Spr_fade_put"); }
void Spr_page_load(void) { pc_stub("Spr_page_load"); }
void Spr_sprt_alpha_put(void) { pc_stub("Spr_sprt_alpha_put"); }
void Spr_sprt_put(void) { pc_stub("Spr_sprt_put"); }
void Spr_tex_free(void) { pc_stub("Spr_tex_free"); }
void Spr_tile_put(void) { pc_stub("Spr_tile_put"); }
void Spr_tim_load(void) { pc_stub("Spr_tim_load"); }
void Swap16(void) { pc_stub("Swap16"); }
void TEXGetGXTexObjFromPalette(void) { pc_stub("TEXGetGXTexObjFromPalette"); }
void TEXGetPalette(void) { pc_stub("TEXGetPalette"); }
void TEXReleasePalette(void) { pc_stub("TEXReleasePalette"); }
void Task_chain(void) { pc_stub("Task_chain"); }
void Task_execute(void) { pc_stub("Task_execute"); }
void Task_exit(void) { pc_stub("Task_exit"); }
void Task_signal(void) { pc_stub("Task_signal"); }
void Task_sleep(void) { pc_stub("Task_sleep"); }
void Task_suspend(void) { pc_stub("Task_suspend"); }
void Title(void) { pc_stub("Title"); }
void Trans_work_clr(void) { pc_stub("Trans_work_clr"); }
void Vram_clr(void) { pc_stub("Vram_clr"); }
void Xa_control(void) { pc_stub("Xa_control"); }
void func_34000(void) { pc_stub("func_34000"); }
void gte_avsz4(void) { pc_stub("gte_avsz4"); }
void gte_ldv0(void) { pc_stub("gte_ldv0"); }
void gte_rtps(void) { pc_stub("gte_rtps"); }
void gte_stdp(void) { pc_stub("gte_stdp"); }
void gte_stflg(void) { pc_stub("gte_stflg"); }
void gte_stsxy(void) { pc_stub("gte_stsxy"); }
void gte_stsxy3(void) { pc_stub("gte_stsxy3"); }
void gte_stsz(void) { pc_stub("gte_stsz"); }
void gte_stsz3(void) { pc_stub("gte_stsz3"); }
