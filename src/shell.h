#ifndef CHUMRUNNER_SHELL_H
#define CHUMRUNNER_SHELL_H

/*
 * The front-end shell around the campaign: title screen and main menu,
 * attract demo, pause menu, settings, controls reference, Dossier records,
 * credits, confirmations, mode-change wipes, and toasts.
 *
 * The shell is deliberately outside game_state. It never changes campaign
 * rules or the save format; it asks the runtime to act through commands.
 * All of its logic is deterministic and driven by abstract inputs, so it
 * is tested headlessly the same way the campaign is.
 */

#include "game.h"
#include "records.h"
#include "settings.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "kilix_top_down.h"
#include "kilix_top_down_soft.h"

typedef enum chum_shell_screen {
    CHUM_SHELL_NONE = 0,
    CHUM_SHELL_TITLE,
    CHUM_SHELL_ATTRACT,
    CHUM_SHELL_PAUSE,
    CHUM_SHELL_SETTINGS,
    CHUM_SHELL_CONTROLS,
    CHUM_SHELL_DOSSIER,
    CHUM_SHELL_CREDITS,
    CHUM_SHELL_CONFIRM,
    CHUM_SHELL_SCREEN_COUNT
} chum_shell_screen;

typedef enum chum_shell_input {
    CHUM_SHELL_IN_UP = 0,
    CHUM_SHELL_IN_DOWN,
    CHUM_SHELL_IN_LEFT,
    CHUM_SHELL_IN_RIGHT,
    CHUM_SHELL_IN_CONFIRM,
    CHUM_SHELL_IN_BACK,
    CHUM_SHELL_IN_HELP,
    CHUM_SHELL_IN_OTHER
} chum_shell_input;

typedef enum chum_shell_command {
    CHUM_SHELL_CMD_NONE = 0,
    CHUM_SHELL_CMD_CONTINUE,
    CHUM_SHELL_CMD_NEW_CAMPAIGN,
    CHUM_SHELL_CMD_RESUME,
    CHUM_SHELL_CMD_SAVE,
    CHUM_SHELL_CMD_LOAD,
    CHUM_SHELL_CMD_QUIT_TO_TITLE,
    CHUM_SHELL_CMD_QUIT,
    CHUM_SHELL_CMD_SETTINGS_CHANGED,
    CHUM_SHELL_CMD_FRAME_CHANGED
} chum_shell_command;

typedef enum chum_shell_confirm {
    CHUM_CONFIRM_NONE = 0,
    CHUM_CONFIRM_NEW_CAMPAIGN,
    CHUM_CONFIRM_QUIT_TO_TITLE,
    CHUM_CONFIRM_QUIT,
    CHUM_CONFIRM_LOAD
} chum_shell_confirm;

typedef enum chum_shell_feedback {
    CHUM_SHELL_FEEDBACK_NONE = 0,
    CHUM_SHELL_FEEDBACK_MOVE,
    CHUM_SHELL_FEEDBACK_CONFIRM,
    CHUM_SHELL_FEEDBACK_BACK,
    CHUM_SHELL_FEEDBACK_DENIED
} chum_shell_feedback;

#define CHUM_SHELL_MENU_MAX 9
#define CHUM_SHELL_CONTROLS_PAGES 5
#define CHUM_SHELL_ATTRACT_SCENES 5
#define CHUM_SHELL_ATTRACT_SCENE_TICKS 270u
#define CHUM_SHELL_ATTRACT_IDLE_TICKS 750u
#define CHUM_SHELL_WIPE_TICKS 12u
#define CHUM_SHELL_TOAST_TICKS 75u
#define CHUM_SHELL_SETTINGS_VISIBLE 9

typedef struct chum_shell_rect {
    float x;
    float y;
    float w;
    float h;
} chum_shell_rect;

typedef struct chum_shell {
    chum_shell_screen screen;
    chum_shell_screen back_screen;
    chum_shell_confirm confirm;
    int confirm_cursor;
    int title_cursor;
    int pause_cursor;
    int settings_cursor;
    int settings_scroll;
    int controls_page;
    int hover;
    bool has_save;
    bool campaign_live;
    bool quit_requested;
    uint32_t ticks;
    uint32_t screen_ticks;
    uint32_t idle_ticks;
    /* attract demo */
    int attract_scene;
    uint32_t attract_ticks;
    game_state *demo;
    /* mode-change wipe */
    uint32_t wipe_ticks;
    int wipe_from_mode;
    bool wipe_primed;
    /* pointer, in logical frame coordinates */
    bool pointer_valid;
    float pointer_x;
    float pointer_y;
    /* toast */
    char toast[72];
    uint32_t toast_ticks;
    chum_shell_feedback feedback;
    game_mode help_mode;
} chum_shell;

/* demo storage is supplied by the caller so the shell owns no heap. */
void chum_shell_init(chum_shell *shell, game_state *demo_storage,
                     bool has_save);
void chum_shell_open_title(chum_shell *shell);
void chum_shell_open_pause(chum_shell *shell, game_mode mode);
bool chum_shell_pause_on_back(chum_shell *shell, game_mode mode,
                              bool keyboard);
void chum_shell_open_controls(chum_shell *shell, game_mode mode);
bool chum_shell_active(const chum_shell *shell);
/* Whether gameplay should advance under the shell this frame. */
bool chum_shell_blocks_game(const chum_shell *shell);

chum_shell_command chum_shell_input_event(
    chum_shell *shell, chum_settings *settings, chum_shell_input input);
/* Pointer position in logical frame space; returns true if hover moved. */
bool chum_shell_pointer_move(chum_shell *shell, float x, float y);
/* kitty-input button 1 selects and button 3 goes back. */
chum_shell_command chum_shell_pointer_click(
    chum_shell *shell, chum_settings *settings, float x, float y,
    int button);
chum_shell_command chum_shell_pointer_wheel(
    chum_shell *shell, chum_settings *settings, int direction);
/* Conversation response row under a logical point, or -1. Rows are drawn
   at y 156 + 13n between x 10 and 310 (render_story.c); a click on row n
   chooses that route exactly as its number key does. */
#define CHUM_SHELL_DIALOGUE_ROWS 4
int chum_shell_dialogue_row_at(float x, float y);

/* One fixed update (30 Hz). `game` is the live campaign, or NULL. */
void chum_shell_update(chum_shell *shell, const chum_settings *settings,
                       const game_state *game);
void chum_shell_toast(chum_shell *shell, const char *text);
/* Consume the menu feedback generated by the last input. */
chum_shell_feedback chum_shell_take_feedback(chum_shell *shell);

/* Menus and layout shared by input hit-testing and the renderer. */
int chum_shell_menu_count(const chum_shell *shell);
const char *chum_shell_menu_label(const chum_shell *shell, int index);
bool chum_shell_menu_enabled(const chum_shell *shell, int index);
int chum_shell_menu_cursor(const chum_shell *shell);
bool chum_shell_item_rect(const chum_shell *shell, int index,
                          chum_shell_rect *rect);
const char *chum_shell_confirm_text(const chum_shell *shell);

/* Controls reference pages. */
const char *chum_shell_controls_title(int page);
int chum_shell_controls_rows(int page);
bool chum_shell_controls_row(int page, int row, const char **keys,
                             const char **action);
int chum_shell_controls_page_for_mode(game_mode mode);

/* Attract demo scenes are real campaign states driven by a script. */
const char *chum_shell_attract_caption(int scene);
bool chum_shell_attract_prepare(game_state *demo, int scene);
void chum_shell_attract_step(game_state *demo, int scene, uint32_t tick);

/* Rendering (render_shell.c). */
bool chum_shell_graphics_init(void);
void chum_shell_graphics_shutdown(void);
bool chum_shell_title_art_ready(void);
/* Draws the shell over (or instead of) the already rendered game frame. */
bool chum_shell_render(ki_td_soft_renderer *renderer,
                       const chum_shell *shell,
                       const chum_settings *settings,
                       const chum_records *records,
                       const game_state *game);
/* Logical-frame view used by the shell and the game for a renderer size. */
bool chum_shell_view(const ki_td_soft_renderer *renderer, ki_td_view *view);

/* Headless verification (main_shell_tests.c). */
int shell_test(void);
int shell_render_test(const char *directory);

#endif
