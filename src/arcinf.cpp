#include "armcave.h"
#include "game.hpp"
#include "video.hpp"
#include "audio.hpp"
#include "konzetsu.hpp"
#include "security.hpp"
#include "autoplay.hpp"
#include "settings.hpp"
#include "skill.hpp"
#include "potential.hpp"

extern "C" void init(void)
{
    new_cpp_func(redirect_path, x0);
    new_asm_func(
        path_tramp_asm,
        stp x29, x30, [ sp, # - 0x20 ] !;
        mov x29, sp; str x19, [ sp, #0x10 ]; mov x19, x0; mov x0, x1; bl redirect_path; mov x1, x0; mov x0, x19; ldr x19, [ sp, #0x10 ]; ldp x29, x30, [sp], #0x20; PRO_PATH_TRAMP; b OFF_PATH_TRAMP_NEXT);
    new_cpp_func(rewrite_built_path, x0, x1);
    new_asm_func(build_disk_path_orig, PRO_BUILD_DISK_PATH; b OFF_BuildDiskPath_NEXT);
    new_asm_func(
        build_path_tramp_asm,
        stp x29, x30, [ sp, # - 0x20 ] !;
        mov x29, sp; stp x19, x20, [ sp, #0x10 ]; mov x19, x0; mov x20, x8; bl build_disk_path_orig; mov x0, x19; mov x1, x20; bl rewrite_built_path; mov x0, x20; ldp x19, x20, [ sp, #0x10 ]; ldp x29, x30, [sp], #0x20; ret);
    new_cpp_func(video_exists_hook);
    patch_asm(OFF_PATH_TRAMP, "b path_tramp_asm", EXP_PATH_TRAMP);
    patch_asm(OFF_IS_FILE_EXIST_THUNK, "b video_exists_hook", EXP_IS_FILE_EXIST_THUNK);
    patch_asm(OFF_BuildDiskPath, "b build_path_tramp_asm", EXP_BUILD_DISK_PATH);

    new_cpp_func(hook_play_song_preview);
    new_asm_func(
        play_song_preview_tramp_asm,
        b L_entry;
        L_orig : PRO_PLAY_SONG_PREVIEW; b OFF_PlaySongPreview_NEXT; L_entry : adr x3, L_orig; b hook_play_song_preview);
    patch_asm(OFF_PlaySongPreview, "b play_song_preview_tramp_asm", EXP_PLAY_SONG_PREVIEW);

    new_asm_func(
        konzetsu_obscure_stub,
        adrl x16, g_konzetsu_state;
        ldr w16, [x16]; cbz w16, 1f; mov w0, #1; b OFF_Konzetsu_ObscurePath_NEXT; 1 : str x30, [ sp, # - 0x10 ] !; bl OFF_Konzetsu_CheckFn; ldr x30, [sp], #0x10; b OFF_Konzetsu_ObscurePath_NEXT);
    new_asm_func(
        konzetsu_warp_stub,
        adrl x16, g_konzetsu_state;
        ldr w16, [ x16, #4 ]; cbz w16, 1f; mov w0, #2; b OFF_Konzetsu_Warp_NEXT; 1 : str x30, [ sp, # - 0x10 ] !; bl OFF_Konzetsu_CheckFn; ldr x30, [sp], #0x10; b OFF_Konzetsu_Warp_NEXT);
    new_asm_func(
        konzetsu_bound_stub,
        adrl x16, g_konzetsu_state;
        ldr w16, [ x16, #8 ]; cbz w16, 1f; mov w26, #3; b OFF_Konzetsu_Bound_NEXT; 1 : mov w26, w0; b OFF_Konzetsu_Bound_NEXT);
    patch_asm(OFF_Konzetsu_ObscurePath, "b konzetsu_obscure_stub", EXP_KONZETSU_OBSCURE);
    patch_asm(OFF_LogicChart_setupNotesFromParsed_Warp, "b konzetsu_warp_stub", EXP_KONZETSU_WARP);
    patch_asm(OFF_LogicChart_setupNotesFromParsed_Bound, "b konzetsu_bound_stub", EXP_KONZETSU_BOUND);

#if enableSecurityHook
    new_asm_func(
        security_not_saved_stub,
        adrl x16, g_security_force_not_saved;
        ldr w9, [x16]; cbz w9, 1f; mov w9, #1; b OFF_SEC_NOTSAVED_NEXT; 1 : PRO_SEC_NOTSAVED_ORIG; b OFF_SEC_NOTSAVED_NEXT);
    patch_asm(OFF_SEC_NOTSAVED_SET, "b security_not_saved_stub", EXP_SEC_NOTSAVED_SET);
#endif

    new_cpp_func(hook_ap_scan);
    new_asm_func(
        ap_scan_tramp_asm,
        b L_entry;
        L_orig : PRO_AP_SCAN; b OFF_AP_SCAN_NEXT; L_entry : adr x2, L_orig; b hook_ap_scan);
    new_asm_func(
        ap_miss_note_stub,
        adrl x16, g_ap_enabled;
        ldr w16, [x16]; cbnz w16, 1f; str x30, [ sp, # - 0x10 ] !; bl OFF_AP_MISS_HANDLER; ldr x30, [sp], #0x10; b OFF_AP_MISS_NOTE_NEXT; 1 : str x1, [ sp, # - 0x10 ] !; ldr x0, [ x19, #0x38 ]; mov w2, #0; mov w3, #0; mov w4, wzr; mov w5, # - 1; ldr x1, [sp]; bl OFF_AP_HIT_FN; ldr x0, [ x19, #0x40 ]; cbz x0, 9f; mov w2, #0; mov w3, #1; ldr x9, [x0]; cbz x9, 9f; ldr x9, [ x9, #0x8 ]; cbz x9, 9f; ldr x1, [sp]; blr x9; 9 : ldr x1, [sp], #0x10; b OFF_AP_MISS_NOTE_SKIP);
    new_asm_func(
        ap_miss_arc_child_stub,
        adrl x16, g_ap_enabled;
        ldr w16, [x16]; cbnz w16, 1f; str x30, [ sp, # - 0x10 ] !; bl OFF_AP_MISS_HANDLER; ldr x30, [sp], #0x10; b OFF_AP_MISS_ARC_CHILD_NEXT; 1 : str x1, [ sp, # - 0x10 ] !; ldr x0, [ x19, #0x38 ]; mov w2, #0; mov w3, #0; mov w4, wzr; mov w5, # - 1; ldr x1, [sp]; bl OFF_AP_HIT_FN; ldr x0, [ x19, #0x40 ]; cbz x0, 9f; mov w2, #0; mov w3, #1; ldr x9, [x0]; cbz x9, 9f; ldr x9, [ x9, #0x8 ]; cbz x9, 9f; ldr x1, [sp]; blr x9; 9 : ldr x1, [sp], #0x10; b OFF_AP_MISS_ARC_CHILD_SKIP);
    new_asm_func(
        ap_window_tap_stub,
        adrl x16, g_ap_enabled;
        ldr w16, [x16]; cbz w16, 1f; mov w8, w10; b OFF_AP_WINDOW_TAP_NEXT; 1 : PRO_AP_WINDOW_TAP; b OFF_AP_WINDOW_TAP_NEXT);
    new_asm_func(
        ap_window_arctap_stub,
        adrl x16, g_ap_enabled;
        ldr w16, [x16]; cbz w16, 1f; mov w8, w10; b OFF_AP_WINDOW_ARCTAP_NEXT; 1 : PRO_AP_WINDOW_ARCTAP; b OFF_AP_WINDOW_ARCTAP_NEXT);
    new_asm_func(
        ap_window_note_stub,
        adrl x16, g_ap_enabled;
        ldr w16, [x16]; cbz w16, 1f; mov w8, w10; b OFF_AP_WINDOW_NOTE_NEXT; 1 : PRO_AP_WINDOW_NOTE; b OFF_AP_WINDOW_NOTE_NEXT);
    patch_asm(OFF_AP_SCAN, "b ap_scan_tramp_asm", EXP_AP_SCAN);
    patch_asm(OFF_AP_MISS_NOTE, "b ap_miss_note_stub", EXP_AP_MISS_NOTE);
    patch_asm(OFF_AP_MISS_ARC_CHILD, "b ap_miss_arc_child_stub", EXP_AP_MISS_ARC_CHILD);
    patch_asm(OFF_AP_WINDOW_TAP, "b ap_window_tap_stub", EXP_AP_WINDOW_TAP);
    patch_asm(OFF_AP_WINDOW_ARCTAP, "b ap_window_arctap_stub", EXP_AP_WINDOW_ARCTAP);
    patch_asm(OFF_AP_WINDOW_NOTE, "b ap_window_note_stub", EXP_AP_WINDOW_NOTE);

    new_cpp_func(onAutoPlayGet);
    new_cpp_func(onAutoPlayTap);
    new_cpp_func(onShowPotentialGet);
    new_cpp_func(onShowPotentialTap);
    new_cpp_func(onCreditsLine);
    new_cpp_func(onCreateUiNode);
    new_cpp_func(onCreateMainContentBase);
    new_asm_func(credits_line_tramp_asm, b L_entry; L_orig : PRO_CREDITS_LINE; b OFF_CREDITS_LINE_NEXT; L_entry : adr x5, L_orig; b onCreditsLine);
    new_asm_func(create_ui_node_tramp_asm, b L_entry; L_orig : PRO_CREATE_UI_NODE; b OFF_CREATE_UI_NODE_NEXT; L_entry : adr x1, L_orig; b onCreateUiNode);
    new_asm_func(create_main_content_base_tramp_asm, b L_entry; L_orig : PRO_CREATE_MAIN_CONTENT_BASE; b OFF_CreateMainContentBase_NEXT; L_entry : adr x2, L_orig; b onCreateMainContentBase);
    patch_asm(OFF_SET_AUTOPLAY_TBZ_BYTE, "nop", EXP_SET_AUTOPLAY_TBZ_BYTE);
    patch_asm(OFF_SET_AUTOPLAY_TBZ_VIRT, "nop", EXP_SET_AUTOPLAY_TBZ_VIRT);
    patch_asm(OFF_SET_PTT_TBZ_BYTE, "nop", EXP_SET_PTT_TBZ_BYTE);
    patch_asm(OFF_SET_PTT_TBZ_VIRT, "nop", EXP_SET_PTT_TBZ_VIRT);
    patch_asm(OFF_SET_AUTOPLAY_GET, "b onAutoPlayGet", EXP_SET_AUTOPLAY_GET);
    patch_asm(OFF_SET_AUTOPLAY_TAP, "b onAutoPlayTap", EXP_SET_AUTOPLAY_TAP);
    patch_asm(OFF_SET_PTT_GET, "b onShowPotentialGet", EXP_SET_PTT_GET);
    patch_asm(OFF_SET_PTT_TAP, "b onShowPotentialTap", EXP_SET_PTT_TAP);
    patch_asm(OFF_SettingsDialog_createMainContentBase, "b create_main_content_base_tramp_asm", EXP_CREATE_MAIN_CONTENT_BASE);
    patch_asm(OFF_CREDITS_LINE, "b credits_line_tramp_asm", EXP_CREDITS_LINE);
    patch_asm(OFF_CREATE_UI_NODE, "b create_ui_node_tramp_asm", EXP_CREATE_UI_NODE);

    new_cpp_func(onRenderCharUI);
    new_cpp_func(onAwakenCheck);
    new_cpp_func(onModifyCharState);
    new_cpp_func(onRefreshCharState);
    new_cpp_func(setupSkill);
    new_asm_func(render_char_ui_tramp_asm, b L_entry; L_orig : PRO_RENDER_CHAR_UI; b OFF_RenderCharUI_NEXT; L_entry : adr x1, L_orig; b onRenderCharUI);
    new_asm_func(modify_char_state_tramp_asm, b L_entry; L_orig : PRO_MODIFY_CHAR_STATE; b OFF_ModifyCharState_NEXT; L_entry : adr x5, L_orig; mov x6, x30; b onModifyCharState);
    new_asm_func(refresh_char_state_tramp_asm, b L_entry; L_orig : PRO_REFRESH_CHAR_STATE; b OFF_RefreshCharState_NEXT; L_entry : adr x2, L_orig; mov x3, x30; b onRefreshCharState);
    new_asm_func(
        on_userslot1_asm,
        cbz x9, L_fake;
        ldr x9, [ x9, #0xd0 ]; cbz x9, L_fake; ldrb w17, [ x9, #0x28 ]; tbz w17, #0, L_sso; ldr x16, [ x9, #0x38 ]; cbz x16, L_fake; ldr x16, [ x9, #0x30 ]; cmp x16, #256; b.lo L_done; b L_fake; L_sso : cmp w17, #44; b.ls L_done; L_fake :; adrl x9, g_fake_user; L_done :; b OFF_CHAR101USERNAME_NEXT);
    patch_asm(OFF_Init, "b setupSkill", EXP_INIT);
    patch_asm(OFF_RefreshCharState, "b refresh_char_state_tramp_asm", EXP_REFRESH_CHAR_STATE);
    patch_asm(OFF_RenderCharUI, "b render_char_ui_tramp_asm", EXP_RENDER_CHAR_UI);
    patch_asm(OFF_AwakenCheck, "b onAwakenCheck", EXP_AWAKEN_CHECK);
    patch_asm(OFF_ModifyCharState, "b modify_char_state_tramp_asm", EXP_MODIFY_CHAR_STATE);
    patch_asm(OFF_CHAR101USERNAME_SITE, "b on_userslot1_asm", EXP_CHAR101USERNAME_SITE);

    new_cpp_func(onPanel);
    new_cpp_func(onOfflineResult);
    new_cpp_func(onTopBarInit);
    new_asm_func(rating_panel_tramp_asm, b L_entry; L_orig : PRO_RATING_PANEL; b OFF_RatingPanel_NEXT; L_entry : adr x1, L_orig; b onPanel);
    new_asm_func(offline_result_tramp_asm, b L_entry; L_orig : PRO_OFFLINE_RESULT; b OFF_OfflineResult_NEXT; L_entry : adr x2, L_orig; b onOfflineResult);
    new_asm_func(top_bar_init_tramp_asm, b L_entry; L_orig : PRO_TOP_BAR_INIT; b OFF_TopBarInit_NEXT; L_entry : adr x7, L_orig; b onTopBarInit);
    patch_asm(OFF_RatingPanel, "b rating_panel_tramp_asm", EXP_RATING_PANEL);
    patch_asm(OFF_OfflineResult, "b offline_result_tramp_asm", EXP_OFFLINE_RESULT);
    patch_asm(OFF_TopBarInit, "b top_bar_init_tramp_asm", EXP_TOP_BAR_INIT);
}
