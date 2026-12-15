/*
 * Front-end shell state machine: menus, confirmations, attract demo,
 * controls reference, wipes, and toasts. Rendering is in render_shell.c.
 */

#include "shell.h"

#include <stdio.h>
#include <string.h>

typedef enum title_item {
    TITLE_CONTINUE = 0,
    TITLE_NEW,
    TITLE_SETTINGS,
    TITLE_CONTROLS,
    TITLE_DOSSIER,
    TITLE_CREDITS,
    TITLE_QUIT,
    TITLE_COUNT
} title_item;

typedef enum pause_item {
    PAUSE_RESUME = 0,
    PAUSE_SAVE,
    PAUSE_LOAD,
    PAUSE_SETTINGS,
    PAUSE_CONTROLS,
    PAUSE_DOSSIER,
    PAUSE_TO_TITLE,
    PAUSE_QUIT,
    PAUSE_COUNT
} pause_item;

static const char *const TITLE_LABELS[TITLE_COUNT] = {
    "CONTINUE", "NEW CAMPAIGN", "SETTINGS", "CONTROLS", "DOSSIER",
    "CREDITS", "QUIT"
};

static const char *const PAUSE_LABELS[PAUSE_COUNT] = {
    "RESUME", "SAVE CAMPAIGN", "LOAD LAST SAVE", "SETTINGS", "CONTROLS",
    "DOSSIER", "QUIT TO TITLE", "QUIT GAME"
};

/* ---- controls reference ---------------------------------------------- */

typedef struct controls_row {
    const char *keys;
    const char *action;
} controls_row;

typedef struct controls_page {
    const char *title;
    const controls_row *rows;
    int count;
} controls_page;

static const controls_row EXPLORE_ROWS[] = {
    {"WASD / ARROWS", "Walk the district; walk into exits to travel"},
    {"ENTER / SPACE", "Talk, use, enter, or act on what you face"},
    {"F", "Toggle stealth movement near security"},
    {"H  G  L", "Negotiate, bypass, or charm a checkpoint"},
    {"B", "Start a fight with the facility's guards"},
    {"M", "Jack into the local Matrix host"},
    {"J  K  I", "Journal, character sheet, inventory"},
    {"V  P  T", "Vendor counter, services, pocket terminal"},
    {"Z  X", "Cycle weapon / armor on the active runner"},
    {"F5  F9", "Quick save / quick load"},
    {"ESC", "Pause menu"},
    {"F1  ?", "This reference, for the current screen"}
};

static const controls_row TACTICAL_ROWS[] = {
    {"WASD / ARROWS", "Move the active runner (costs AP)"},
    {"ENTER / SPACE", "Fire at the target; confirm aimed shots"},
    {"1-8", "Aim, role, cover, swap, watch, target, item, reload"},
    {"9  0", "Melee strike / non-lethal takedown"},
    {"Z", "Fire if aiming, otherwise melee"},
    {"E", "Interact: doors, terminals, objectives"},
    {"L  C  U", "Cast, cycle, or release a spell"},
    {"P", "Change posture (aggressive, careful, support)"},
    {"T", "Tactical pause: plan without the clock"},
    {"ESC", "Pause menu"},
    {"BACKSPACE", "Cancel aim, or retreat from an exit cell"}
};

static const controls_row MATRIX_ROWS[] = {
    {"WASD / ARROWS", "Move between host nodes"},
    {"1  2  3", "Run SPOOF, SLEAZE, or SPIKE"},
    {"Q  E", "Select previous / next program"},
    {"L", "Load the selected program into memory"},
    {"M", "Toggle the host map"},
    {"ENTER", "Act on the current node or objective"},
    {"ESC", "Pause menu"},
    {"BACKSPACE", "Disconnect (trace stays with you)"}
};

static const controls_row STORY_ROWS[] = {
    {"W/S  UP/DOWN", "Choose a response"},
    {"1-4", "Pick a visible response directly"},
    {"Y  N", "Accept or refuse a yes/no offer"},
    {"ENTER / SPACE", "Finish the line, then confirm"},
    {"ESC", "Defer a conversation; skip a cinematic"},
    {"HOLD S", "Hold to skip a cinematic"},
    {"M", "Toggle reduced motion in cinematics"},
    {"A/D  W/S  X", "Runner, row, and page on preparation screens"}
};

static const controls_row DEVICE_ROWS[] = {
    {"MOUSE MOVE", "Highlight menu rows and settings"},
    {"LEFT CLICK", "Choose; in play, confirm the current action"},
    {"RIGHT CLICK", "Back / cancel"},
    {"WHEEL", "Scroll lists and choices"},
    {"D-PAD / STICK", "Move and select (Linux joystick)"},
    {"A  B", "Confirm / back"},
    {"START", "Pause menu"},
    {"CONTROLS.CFG", "Rebind keys and buttons; see README"}
};

#define ROWS(array) (array), (int)(sizeof(array) / sizeof((array)[0]))

static const controls_page CONTROL_PAGES[CHUM_SHELL_CONTROLS_PAGES] = {
    {"EXPLORE", ROWS(EXPLORE_ROWS)},
    {"TACTICAL", ROWS(TACTICAL_ROWS)},
    {"MATRIX", ROWS(MATRIX_ROWS)},
    {"STORY", ROWS(STORY_ROWS)},
    {"MOUSE+PAD", ROWS(DEVICE_ROWS)}
};

const char *chum_shell_controls_title(int page)
{
    return page >= 0 && page < CHUM_SHELL_CONTROLS_PAGES ?
        CONTROL_PAGES[page].title : "";
}

int chum_shell_controls_rows(int page)
{
    return page >= 0 && page < CHUM_SHELL_CONTROLS_PAGES ?
        CONTROL_PAGES[page].count : 0;
}

bool chum_shell_controls_row(int page, int row, const char **keys,
                             const char **action)
{
    if (page < 0 || page >= CHUM_SHELL_CONTROLS_PAGES || row < 0 ||
        row >= CONTROL_PAGES[page].count)
        return false;
    if (keys) *keys = CONTROL_PAGES[page].rows[row].keys;
    if (action) *action = CONTROL_PAGES[page].rows[row].action;
    return true;
}

int chum_shell_controls_page_for_mode(game_mode mode)
{
    switch (mode) {
    case GAME_MODE_ENCOUNTER: return 1;
    case GAME_MODE_MATRIX: return 2;
    case GAME_MODE_DIALOGUE:
    case GAME_MODE_CINEMATIC:
    case GAME_MODE_INTERLUDE:
    case GAME_MODE_JOURNAL:
    case GAME_MODE_NEW_GAME:
    case GAME_MODE_CHARACTER:
    case GAME_MODE_INVENTORY:
    case GAME_MODE_VENDOR:
    case GAME_MODE_SERVICES:
    case GAME_MODE_TERMINAL:
        return 3;
    case GAME_MODE_WORLD:
    default:
        return 0;
    }
}

/* ---- lifecycle -------------------------------------------------------- */

static void set_screen(chum_shell *shell, chum_shell_screen screen)
{
    shell->screen = screen;
    shell->screen_ticks = 0u;
    shell->hover = -1;
}

void chum_shell_init(chum_shell *shell, game_state *demo_storage,
                     bool has_save)
{
    if (!shell) return;
    (void)memset(shell, 0, sizeof *shell);
    shell->demo = demo_storage;
    shell->has_save = has_save;
    shell->hover = -1;
    shell->wipe_from_mode = -1;
    shell->title_cursor = has_save ? TITLE_CONTINUE : TITLE_NEW;
    shell->screen = CHUM_SHELL_TITLE;
    shell->back_screen = CHUM_SHELL_TITLE;
}

void chum_shell_open_title(chum_shell *shell)
{
    if (!shell) return;
    shell->campaign_live = false;
    shell->back_screen = CHUM_SHELL_TITLE;
    shell->confirm = CHUM_CONFIRM_NONE;
    shell->idle_ticks = 0u;
    if (!shell->has_save && shell->title_cursor == TITLE_CONTINUE)
        shell->title_cursor = TITLE_NEW;
    set_screen(shell, CHUM_SHELL_TITLE);
}

void chum_shell_open_pause(chum_shell *shell, game_mode mode)
{
    if (!shell) return;
    shell->help_mode = mode;
    shell->pause_cursor = PAUSE_RESUME;
    shell->back_screen = CHUM_SHELL_PAUSE;
    set_screen(shell, CHUM_SHELL_PAUSE);
}

bool chum_shell_pause_on_back(chum_shell *shell, game_mode mode,
                              bool keyboard)
{
    if (!shell || chum_shell_active(shell)) return false;
    /* The east button still cancels targeting or leaves the Matrix. */
    if (mode != GAME_MODE_WORLD &&
        !(keyboard && (mode == GAME_MODE_ENCOUNTER ||
                       mode == GAME_MODE_MATRIX)))
        return false;
    chum_shell_open_pause(shell, mode);
    return true;
}

void chum_shell_open_controls(chum_shell *shell, game_mode mode)
{
    if (!shell) return;
    shell->help_mode = mode;
    shell->controls_page = chum_shell_controls_page_for_mode(mode);
    if (shell->screen == CHUM_SHELL_NONE)
        shell->back_screen = CHUM_SHELL_NONE;
    else if (shell->screen == CHUM_SHELL_TITLE ||
             shell->screen == CHUM_SHELL_PAUSE)
        shell->back_screen = shell->screen;
    set_screen(shell, CHUM_SHELL_CONTROLS);
}

bool chum_shell_active(const chum_shell *shell)
{
    return shell && shell->screen != CHUM_SHELL_NONE;
}

bool chum_shell_blocks_game(const chum_shell *shell)
{
    return chum_shell_active(shell);
}

void chum_shell_toast(chum_shell *shell, const char *text)
{
    if (!shell || !text) return;
    (void)snprintf(shell->toast, sizeof shell->toast, "%s", text);
    shell->toast_ticks = CHUM_SHELL_TOAST_TICKS;
}

chum_shell_feedback chum_shell_take_feedback(chum_shell *shell)
{
    chum_shell_feedback feedback;
    if (!shell) return CHUM_SHELL_FEEDBACK_NONE;
    feedback = shell->feedback;
    shell->feedback = CHUM_SHELL_FEEDBACK_NONE;
    return feedback;
}

/* ---- menus and layout -------------------------------------------------- */

int chum_shell_menu_count(const chum_shell *shell)
{
    if (!shell) return 0;
    switch (shell->screen) {
    case CHUM_SHELL_TITLE: return TITLE_COUNT;
    case CHUM_SHELL_PAUSE: return PAUSE_COUNT;
    case CHUM_SHELL_SETTINGS: return CHUM_SETTING_COUNT + 1;
    case CHUM_SHELL_CONTROLS: return CHUM_SHELL_CONTROLS_PAGES;
    case CHUM_SHELL_CONFIRM: return 2;
    case CHUM_SHELL_DOSSIER:
    case CHUM_SHELL_CREDITS: return 1;
    case CHUM_SHELL_NONE:
    case CHUM_SHELL_ATTRACT:
    case CHUM_SHELL_SCREEN_COUNT:
    default: return 0;
    }
}

const char *chum_shell_menu_label(const chum_shell *shell, int index)
{
    if (!shell || index < 0 || index >= chum_shell_menu_count(shell))
        return "";
    switch (shell->screen) {
    case CHUM_SHELL_TITLE: return TITLE_LABELS[index];
    case CHUM_SHELL_PAUSE: return PAUSE_LABELS[index];
    case CHUM_SHELL_SETTINGS:
        return index < CHUM_SETTING_COUNT ?
            chum_setting_label((chum_setting_id)index) : "DONE";
    case CHUM_SHELL_CONTROLS: return chum_shell_controls_title(index);
    case CHUM_SHELL_CONFIRM: return index == 0 ? "CONFIRM" : "CANCEL";
    case CHUM_SHELL_DOSSIER:
    case CHUM_SHELL_CREDITS: return "BACK";
    case CHUM_SHELL_NONE:
    case CHUM_SHELL_ATTRACT:
    case CHUM_SHELL_SCREEN_COUNT:
    default: return "";
    }
}

bool chum_shell_menu_enabled(const chum_shell *shell, int index)
{
    if (!shell || index < 0 || index >= chum_shell_menu_count(shell))
        return false;
    if (shell->screen == CHUM_SHELL_TITLE && index == TITLE_CONTINUE)
        return shell->has_save;
    if (shell->screen == CHUM_SHELL_PAUSE && index == PAUSE_LOAD)
        return shell->has_save;
    return true;
}

int chum_shell_menu_cursor(const chum_shell *shell)
{
    if (!shell) return -1;
    switch (shell->screen) {
    case CHUM_SHELL_TITLE: return shell->title_cursor;
    case CHUM_SHELL_PAUSE: return shell->pause_cursor;
    case CHUM_SHELL_SETTINGS: return shell->settings_cursor;
    case CHUM_SHELL_CONTROLS: return shell->controls_page;
    case CHUM_SHELL_CONFIRM: return shell->confirm_cursor;
    case CHUM_SHELL_DOSSIER:
    case CHUM_SHELL_CREDITS: return 0;
    case CHUM_SHELL_NONE:
    case CHUM_SHELL_ATTRACT:
    case CHUM_SHELL_SCREEN_COUNT:
    default: return -1;
    }
}

bool chum_shell_item_rect(const chum_shell *shell, int index,
                          chum_shell_rect *rect)
{
    chum_shell_rect out = {0};
    if (!shell || !rect || index < 0 ||
        index >= chum_shell_menu_count(shell))
        return false;
    switch (shell->screen) {
    case CHUM_SHELL_TITLE:
        out = (chum_shell_rect){18.0f, 110.0f + (float)index * 15.0f,
                                112.0f, 13.0f};
        break;
    case CHUM_SHELL_PAUSE:
        out = (chum_shell_rect){98.0f, 66.0f + (float)index * 16.0f,
                                124.0f, 14.0f};
        break;
    case CHUM_SHELL_SETTINGS: {
        int visible = index - shell->settings_scroll;
        if (visible < 0 || visible >= CHUM_SHELL_SETTINGS_VISIBLE)
            return false;
        out = (chum_shell_rect){14.0f, 40.0f + (float)visible * 15.0f,
                                292.0f, 14.0f};
        break;
    }
    case CHUM_SHELL_CONTROLS:
        out = (chum_shell_rect){14.0f + (float)index * 59.0f, 28.0f,
                                56.0f, 14.0f};
        break;
    case CHUM_SHELL_CONFIRM:
        out = (chum_shell_rect){index == 0 ? 92.0f : 168.0f, 140.0f,
                                60.0f, 16.0f};
        break;
    case CHUM_SHELL_DOSSIER:
    case CHUM_SHELL_CREDITS:
        out = (chum_shell_rect){130.0f, 212.0f, 60.0f, 14.0f};
        break;
    case CHUM_SHELL_NONE:
    case CHUM_SHELL_ATTRACT:
    case CHUM_SHELL_SCREEN_COUNT:
    default:
        return false;
    }
    *rect = out;
    return true;
}

const char *chum_shell_confirm_text(const chum_shell *shell)
{
    if (!shell) return "";
    switch (shell->confirm) {
    case CHUM_CONFIRM_NEW_CAMPAIGN:
        return "Start a new campaign? Your saved run is replaced at "
               "the next save.";
    case CHUM_CONFIRM_QUIT_TO_TITLE:
        return "Return to the title? The campaign is saved first.";
    case CHUM_CONFIRM_QUIT:
        return "Quit Chumrunner? The campaign is saved first.";
    case CHUM_CONFIRM_LOAD:
        return "Load the last save? Unsaved progress is lost.";
    case CHUM_CONFIRM_NONE:
    default:
        return "";
    }
}

/* ---- input ------------------------------------------------------------- */

static void move_cursor(chum_shell *shell, int *cursor, int direction)
{
    int count = chum_shell_menu_count(shell);
    int next = *cursor;
    int step;
    if (count <= 0) return;
    for (step = 0; step < count; ++step) {
        next = (next + direction + count) % count;
        if (chum_shell_menu_enabled(shell, next)) break;
    }
    if (next != *cursor) shell->feedback = CHUM_SHELL_FEEDBACK_MOVE;
    *cursor = next;
}

static void open_confirm(chum_shell *shell, chum_shell_confirm confirm)
{
    shell->confirm = confirm;
    shell->confirm_cursor = 1;
    shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
    set_screen(shell, CHUM_SHELL_CONFIRM);
}

static void go_back(chum_shell *shell)
{
    chum_shell_screen target = shell->back_screen;
    if (shell->screen == CHUM_SHELL_PAUSE) target = CHUM_SHELL_NONE;
    if (shell->screen == CHUM_SHELL_TITLE) return;
    shell->feedback = CHUM_SHELL_FEEDBACK_BACK;
    if (target == CHUM_SHELL_NONE && !shell->campaign_live)
        target = CHUM_SHELL_TITLE;
    set_screen(shell, target);
    if (target == CHUM_SHELL_TITLE) shell->idle_ticks = 0u;
}

static void clamp_settings_scroll(chum_shell *shell)
{
    if (shell->settings_cursor < shell->settings_scroll)
        shell->settings_scroll = shell->settings_cursor;
    if (shell->settings_cursor >=
        shell->settings_scroll + CHUM_SHELL_SETTINGS_VISIBLE)
        shell->settings_scroll =
            shell->settings_cursor - CHUM_SHELL_SETTINGS_VISIBLE + 1;
    if (shell->settings_scroll < 0) shell->settings_scroll = 0;
}

static chum_shell_command start_game(chum_shell *shell,
                                     chum_shell_command command)
{
    shell->campaign_live = true;
    shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
    shell->wipe_primed = false;
    set_screen(shell, CHUM_SHELL_NONE);
    return command;
}

static chum_shell_command activate(chum_shell *shell,
                                   chum_settings *settings, int index)
{
    if (!chum_shell_menu_enabled(shell, index)) {
        shell->feedback = CHUM_SHELL_FEEDBACK_DENIED;
        return CHUM_SHELL_CMD_NONE;
    }
    switch (shell->screen) {
    case CHUM_SHELL_TITLE:
        shell->title_cursor = index;
        shell->back_screen = CHUM_SHELL_TITLE;
        switch ((title_item)index) {
        case TITLE_CONTINUE:
            return start_game(shell, CHUM_SHELL_CMD_CONTINUE);
        case TITLE_NEW:
            if (shell->has_save) {
                open_confirm(shell, CHUM_CONFIRM_NEW_CAMPAIGN);
                return CHUM_SHELL_CMD_NONE;
            }
            return start_game(shell, CHUM_SHELL_CMD_NEW_CAMPAIGN);
        case TITLE_SETTINGS:
            shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
            set_screen(shell, CHUM_SHELL_SETTINGS);
            return CHUM_SHELL_CMD_NONE;
        case TITLE_CONTROLS:
            shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
            shell->controls_page = 0;
            set_screen(shell, CHUM_SHELL_CONTROLS);
            return CHUM_SHELL_CMD_NONE;
        case TITLE_DOSSIER:
            shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
            set_screen(shell, CHUM_SHELL_DOSSIER);
            return CHUM_SHELL_CMD_NONE;
        case TITLE_CREDITS:
            shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
            set_screen(shell, CHUM_SHELL_CREDITS);
            return CHUM_SHELL_CMD_NONE;
        case TITLE_QUIT:
            shell->feedback = CHUM_SHELL_FEEDBACK_BACK;
            shell->quit_requested = true;
            return CHUM_SHELL_CMD_QUIT;
        case TITLE_COUNT:
        default:
            return CHUM_SHELL_CMD_NONE;
        }
    case CHUM_SHELL_PAUSE:
        shell->pause_cursor = index;
        shell->back_screen = CHUM_SHELL_PAUSE;
        switch ((pause_item)index) {
        case PAUSE_RESUME:
            shell->feedback = CHUM_SHELL_FEEDBACK_BACK;
            set_screen(shell, CHUM_SHELL_NONE);
            return CHUM_SHELL_CMD_RESUME;
        case PAUSE_SAVE:
            shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
            return CHUM_SHELL_CMD_SAVE;
        case PAUSE_LOAD:
            open_confirm(shell, CHUM_CONFIRM_LOAD);
            return CHUM_SHELL_CMD_NONE;
        case PAUSE_SETTINGS:
            shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
            set_screen(shell, CHUM_SHELL_SETTINGS);
            return CHUM_SHELL_CMD_NONE;
        case PAUSE_CONTROLS:
            shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
            shell->controls_page =
                chum_shell_controls_page_for_mode(shell->help_mode);
            set_screen(shell, CHUM_SHELL_CONTROLS);
            return CHUM_SHELL_CMD_NONE;
        case PAUSE_DOSSIER:
            shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
            set_screen(shell, CHUM_SHELL_DOSSIER);
            return CHUM_SHELL_CMD_NONE;
        case PAUSE_TO_TITLE:
            open_confirm(shell, CHUM_CONFIRM_QUIT_TO_TITLE);
            return CHUM_SHELL_CMD_NONE;
        case PAUSE_QUIT:
            open_confirm(shell, CHUM_CONFIRM_QUIT);
            return CHUM_SHELL_CMD_NONE;
        case PAUSE_COUNT:
        default:
            return CHUM_SHELL_CMD_NONE;
        }
    case CHUM_SHELL_SETTINGS:
        shell->settings_cursor = index;
        clamp_settings_scroll(shell);
        if (index >= CHUM_SETTING_COUNT) {
            go_back(shell);
            return CHUM_SHELL_CMD_NONE;
        }
        if (settings &&
            chum_setting_step(settings, (chum_setting_id)index, 1)) {
            shell->feedback = CHUM_SHELL_FEEDBACK_MOVE;
            return chum_setting_restarts_frame((chum_setting_id)index) ?
                CHUM_SHELL_CMD_FRAME_CHANGED :
                CHUM_SHELL_CMD_SETTINGS_CHANGED;
        }
        if (settings && index == CHUM_SETTING_DIFFICULTY) {
            /* Difficulty does not wrap; Enter cycles back to STORY. */
            while (chum_setting_step(settings, CHUM_SETTING_DIFFICULTY, -1))
                ;
            shell->feedback = CHUM_SHELL_FEEDBACK_MOVE;
            return CHUM_SHELL_CMD_SETTINGS_CHANGED;
        }
        if (settings && chum_setting_slider(settings,
                                            (chum_setting_id)index) >= 0) {
            /* A full slider wraps to silence on Enter. */
            while (chum_setting_step(settings, (chum_setting_id)index, -1))
                ;
            shell->feedback = CHUM_SHELL_FEEDBACK_MOVE;
            return CHUM_SHELL_CMD_SETTINGS_CHANGED;
        }
        if (settings && index == CHUM_SETTING_TEXT_SPEED) {
            while (chum_setting_step(settings, CHUM_SETTING_TEXT_SPEED, -1))
                ;
            shell->feedback = CHUM_SHELL_FEEDBACK_MOVE;
            return CHUM_SHELL_CMD_SETTINGS_CHANGED;
        }
        if (settings && index == CHUM_SETTING_BATTLE_SPEED) {
            while (chum_setting_step(settings, CHUM_SETTING_BATTLE_SPEED,
                                     -1))
                ;
            shell->feedback = CHUM_SHELL_FEEDBACK_MOVE;
            return CHUM_SHELL_CMD_SETTINGS_CHANGED;
        }
        shell->feedback = CHUM_SHELL_FEEDBACK_DENIED;
        return CHUM_SHELL_CMD_NONE;
    case CHUM_SHELL_CONTROLS:
        if (index == shell->controls_page) {
            go_back(shell);
        } else {
            shell->controls_page = index;
            shell->feedback = CHUM_SHELL_FEEDBACK_MOVE;
        }
        return CHUM_SHELL_CMD_NONE;
    case CHUM_SHELL_CONFIRM: {
        chum_shell_confirm confirm = shell->confirm;
        shell->confirm_cursor = index;
        shell->confirm = CHUM_CONFIRM_NONE;
        if (index != 0) {
            shell->feedback = CHUM_SHELL_FEEDBACK_BACK;
            set_screen(shell, shell->back_screen);
            return CHUM_SHELL_CMD_NONE;
        }
        switch (confirm) {
        case CHUM_CONFIRM_NEW_CAMPAIGN:
            return start_game(shell, CHUM_SHELL_CMD_NEW_CAMPAIGN);
        case CHUM_CONFIRM_QUIT_TO_TITLE:
            shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
            chum_shell_open_title(shell);
            return CHUM_SHELL_CMD_QUIT_TO_TITLE;
        case CHUM_CONFIRM_QUIT:
            shell->feedback = CHUM_SHELL_FEEDBACK_BACK;
            shell->quit_requested = true;
            return CHUM_SHELL_CMD_QUIT;
        case CHUM_CONFIRM_LOAD:
            shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
            set_screen(shell, CHUM_SHELL_NONE);
            return CHUM_SHELL_CMD_LOAD;
        case CHUM_CONFIRM_NONE:
        default:
            set_screen(shell, shell->back_screen);
            return CHUM_SHELL_CMD_NONE;
        }
    }
    case CHUM_SHELL_DOSSIER:
    case CHUM_SHELL_CREDITS:
        go_back(shell);
        return CHUM_SHELL_CMD_NONE;
    case CHUM_SHELL_NONE:
    case CHUM_SHELL_ATTRACT:
    case CHUM_SHELL_SCREEN_COUNT:
    default:
        return CHUM_SHELL_CMD_NONE;
    }
}

chum_shell_command chum_shell_input_event(
    chum_shell *shell, chum_settings *settings, chum_shell_input input)
{
    int *cursor = NULL;
    if (!shell) return CHUM_SHELL_CMD_NONE;
    shell->idle_ticks = 0u;
    if (shell->screen == CHUM_SHELL_NONE) {
        if (input == CHUM_SHELL_IN_HELP)
            chum_shell_open_controls(shell, shell->help_mode);
        return CHUM_SHELL_CMD_NONE;
    }
    if (shell->screen == CHUM_SHELL_ATTRACT) {
        chum_shell_open_title(shell);
        shell->feedback = CHUM_SHELL_FEEDBACK_BACK;
        return CHUM_SHELL_CMD_NONE;
    }
    if (input == CHUM_SHELL_IN_HELP &&
        shell->screen != CHUM_SHELL_CONTROLS &&
        shell->screen != CHUM_SHELL_CONFIRM) {
        chum_shell_open_controls(shell, shell->help_mode);
        shell->feedback = CHUM_SHELL_FEEDBACK_CONFIRM;
        return CHUM_SHELL_CMD_NONE;
    }
    switch (shell->screen) {
    case CHUM_SHELL_TITLE: cursor = &shell->title_cursor; break;
    case CHUM_SHELL_PAUSE: cursor = &shell->pause_cursor; break;
    case CHUM_SHELL_SETTINGS: cursor = &shell->settings_cursor; break;
    case CHUM_SHELL_CONFIRM: cursor = &shell->confirm_cursor; break;
    case CHUM_SHELL_CONTROLS: cursor = &shell->controls_page; break;
    case CHUM_SHELL_NONE:
    case CHUM_SHELL_ATTRACT:
    case CHUM_SHELL_DOSSIER:
    case CHUM_SHELL_CREDITS:
    case CHUM_SHELL_SCREEN_COUNT:
    default: break;
    }
    switch (input) {
    case CHUM_SHELL_IN_UP:
    case CHUM_SHELL_IN_DOWN: {
        int direction = input == CHUM_SHELL_IN_UP ? -1 : 1;
        if (shell->screen == CHUM_SHELL_CONTROLS ||
            shell->screen == CHUM_SHELL_DOSSIER ||
            shell->screen == CHUM_SHELL_CREDITS)
            return CHUM_SHELL_CMD_NONE;
        if (cursor) move_cursor(shell, cursor, direction);
        if (shell->screen == CHUM_SHELL_SETTINGS)
            clamp_settings_scroll(shell);
        return CHUM_SHELL_CMD_NONE;
    }
    case CHUM_SHELL_IN_LEFT:
    case CHUM_SHELL_IN_RIGHT: {
        int direction = input == CHUM_SHELL_IN_LEFT ? -1 : 1;
        if (shell->screen == CHUM_SHELL_SETTINGS) {
            if (shell->settings_cursor >= CHUM_SETTING_COUNT || !settings)
                return CHUM_SHELL_CMD_NONE;
            if (!chum_setting_step(settings,
                                   (chum_setting_id)shell->settings_cursor,
                                   direction)) {
                shell->feedback = CHUM_SHELL_FEEDBACK_DENIED;
                return CHUM_SHELL_CMD_NONE;
            }
            shell->feedback = CHUM_SHELL_FEEDBACK_MOVE;
            return chum_setting_restarts_frame(
                       (chum_setting_id)shell->settings_cursor) ?
                CHUM_SHELL_CMD_FRAME_CHANGED :
                CHUM_SHELL_CMD_SETTINGS_CHANGED;
        }
        if (shell->screen == CHUM_SHELL_CONTROLS ||
            shell->screen == CHUM_SHELL_CONFIRM) {
            if (cursor) move_cursor(shell, cursor, direction);
        }
        return CHUM_SHELL_CMD_NONE;
    }
    case CHUM_SHELL_IN_CONFIRM:
        if (shell->screen == CHUM_SHELL_CONTROLS) {
            go_back(shell);
            return CHUM_SHELL_CMD_NONE;
        }
        return activate(shell, settings, cursor ? *cursor : 0);
    case CHUM_SHELL_IN_BACK:
        if (shell->screen == CHUM_SHELL_TITLE) {
            open_confirm(shell, CHUM_CONFIRM_QUIT);
            return CHUM_SHELL_CMD_NONE;
        }
        if (shell->screen == CHUM_SHELL_CONFIRM) {
            shell->confirm = CHUM_CONFIRM_NONE;
            shell->feedback = CHUM_SHELL_FEEDBACK_BACK;
            set_screen(shell, shell->back_screen);
            return CHUM_SHELL_CMD_NONE;
        }
        if (shell->screen == CHUM_SHELL_PAUSE) {
            shell->feedback = CHUM_SHELL_FEEDBACK_BACK;
            set_screen(shell, CHUM_SHELL_NONE);
            return CHUM_SHELL_CMD_RESUME;
        }
        go_back(shell);
        return CHUM_SHELL_CMD_NONE;
    case CHUM_SHELL_IN_HELP:
        if (shell->screen == CHUM_SHELL_CONTROLS) go_back(shell);
        return CHUM_SHELL_CMD_NONE;
    case CHUM_SHELL_IN_OTHER:
    default:
        return CHUM_SHELL_CMD_NONE;
    }
}

static int hit_item(const chum_shell *shell, float x, float y)
{
    int count = chum_shell_menu_count(shell);
    int index;
    for (index = 0; index < count; ++index) {
        chum_shell_rect rect;
        if (!chum_shell_item_rect(shell, index, &rect)) continue;
        if (x >= rect.x && x < rect.x + rect.w &&
            y >= rect.y && y < rect.y + rect.h)
            return index;
    }
    return -1;
}

bool chum_shell_pointer_move(chum_shell *shell, float x, float y)
{
    int hover;
    if (!shell) return false;
    shell->pointer_valid = true;
    shell->pointer_x = x;
    shell->pointer_y = y;
    hover = hit_item(shell, x, y);
    if (hover == shell->hover) return false;
    shell->hover = hover;
    if (hover >= 0 && chum_shell_menu_enabled(shell, hover)) {
        /* Hover moves keyboard focus so mouse and keys never disagree. */
        switch (shell->screen) {
        case CHUM_SHELL_TITLE: shell->title_cursor = hover; break;
        case CHUM_SHELL_PAUSE: shell->pause_cursor = hover; break;
        case CHUM_SHELL_SETTINGS: shell->settings_cursor = hover; break;
        case CHUM_SHELL_CONFIRM: shell->confirm_cursor = hover; break;
        case CHUM_SHELL_NONE:
        case CHUM_SHELL_ATTRACT:
        case CHUM_SHELL_CONTROLS:
        case CHUM_SHELL_DOSSIER:
        case CHUM_SHELL_CREDITS:
        case CHUM_SHELL_SCREEN_COUNT:
        default: break;
        }
        shell->feedback = CHUM_SHELL_FEEDBACK_MOVE;
    }
    return true;
}

chum_shell_command chum_shell_pointer_click(
    chum_shell *shell, chum_settings *settings, float x, float y,
    int button)
{
    int index;
    if (!shell || (button != 1 && button != 3)) return CHUM_SHELL_CMD_NONE;
    shell->idle_ticks = 0u;
    if (shell->screen == CHUM_SHELL_ATTRACT)
        return chum_shell_input_event(shell, settings, CHUM_SHELL_IN_OTHER);
    if (button == 3)
        return chum_shell_input_event(shell, settings, CHUM_SHELL_IN_BACK);
    (void)chum_shell_pointer_move(shell, x, y);
    index = hit_item(shell, x, y);
    if (index < 0) return CHUM_SHELL_CMD_NONE;
    if (shell->screen == CHUM_SHELL_SETTINGS && index < CHUM_SETTING_COUNT &&
        settings) {
        /* Clicking the left half of a value steps down, right half up. */
        chum_shell_rect rect;
        int direction = 1;
        shell->settings_cursor = index;
        if (chum_shell_item_rect(shell, index, &rect) &&
            x < rect.x + rect.w * 0.72f && x >= rect.x + rect.w * 0.5f)
            direction = -1;
        if (!chum_setting_step(settings, (chum_setting_id)index,
                               direction)) {
            shell->feedback = CHUM_SHELL_FEEDBACK_DENIED;
            return CHUM_SHELL_CMD_NONE;
        }
        shell->feedback = CHUM_SHELL_FEEDBACK_MOVE;
        return chum_setting_restarts_frame((chum_setting_id)index) ?
            CHUM_SHELL_CMD_FRAME_CHANGED : CHUM_SHELL_CMD_SETTINGS_CHANGED;
    }
    return activate(shell, settings, index);
}

int chum_shell_dialogue_row_at(float x, float y)
{
    int row;
    if (!(x >= 10.0f && x < 310.0f && y >= 156.0f)) return -1;
    row = (int)((y - 156.0f) / 13.0f);
    return row < CHUM_SHELL_DIALOGUE_ROWS ? row : -1;
}

chum_shell_command chum_shell_pointer_wheel(
    chum_shell *shell, chum_settings *settings, int direction)
{
    if (!shell || direction == 0) return CHUM_SHELL_CMD_NONE;
    if (shell->screen == CHUM_SHELL_CONTROLS)
        return chum_shell_input_event(
            shell, settings,
            direction < 0 ? CHUM_SHELL_IN_LEFT : CHUM_SHELL_IN_RIGHT);
    return chum_shell_input_event(
        shell, settings,
        direction < 0 ? CHUM_SHELL_IN_UP : CHUM_SHELL_IN_DOWN);
}

/* ---- attract demo ------------------------------------------------------ */

static const char *const ATTRACT_CAPTIONS[CHUM_SHELL_ATTRACT_SCENES] = {
    "EIGHT DISTRICTS. ONE CREW. NO CLEAN JOBS.",
    "POSITIONAL FIREFIGHTS WITH COVER, AMMO, AND MAGIC",
    "JACK IN: OUTRUN THE TRACE, BREAK THE ICE",
    "EVERY CHOICE PERSISTS. LOYALTY IS EARNED.",
    "TWELVE CONTRACTS. FOUR ENDINGS. NO RESETS."
};

const char *chum_shell_attract_caption(int scene)
{
    return scene >= 0 && scene < CHUM_SHELL_ATTRACT_SCENES ?
        ATTRACT_CAPTIONS[scene] : "";
}

bool chum_shell_attract_prepare(game_state *demo, int scene)
{
    if (!demo) return false;
    game_init(demo);
    demo->accessibility_tactical_assist = GAME_TACTICAL_ASSIST_QUICK;
    demo->accessibility_text_speed = GAME_TEXT_SPEED_FAST;
    switch (scene) {
    case 0:
        demo->area_id = 1;
        demo->player_x = 6;
        demo->player_y = 7;
        demo->player_facing = GAME_PLAYER_RIGHT;
        demo->map_mask |= UINT32_C(1) << 1;
        (void)snprintf(demo->message, sizeof demo->message,
                       "Azure Transit after curfew. Keep moving.");
        return true;
    case 1:
        if (game_begin_encounter(demo) != GAME_EVENT_ENCOUNTER)
            return false;
        demo->accessibility_tactical_assist = GAME_TACTICAL_ASSIST_QUICK;
        return true;
    case 2:
        demo->area_id = 1;
        demo->player_x = 14;
        demo->player_y = 7;
        demo->mission_id = 1;
        demo->mission_phase = 3;
        demo->map_mask |= UINT32_C(1) << 1;
        return game_enter_matrix(demo) == GAME_EVENT_MATRIX;
    case 3: {
        const chum_dialogue *dialogue;
        demo->dialogue_id = CHUM_DIALOGUE_COUNT - 1;
        dialogue = game_content_dialogue(demo->dialogue_id);
        if (!dialogue) return false;
        demo->area_id = dialogue->area_id;
        demo->map_mask |= UINT32_C(1) << (unsigned int)dialogue->area_id;
        demo->player_x = game_content_area(demo->area_id)->entry_x;
        demo->player_y = game_content_area(demo->area_id)->entry_y;
        demo->mission_stage = CHUM_MISSION_COUNT - 1;
        demo->mode = GAME_MODE_DIALOGUE;
        demo->dialogue_cursor = 0;
        (void)snprintf(demo->message, sizeof demo->message, "%s",
                       dialogue->prompt);
        return true;
    }
    case 4:
        if (game_cinematic_start(demo, 2) != GAME_EVENT_CINEMATIC)
            return false;
        demo->cinematic_return_mode = GAME_MODE_WORLD;
        return true;
    default:
        return false;
    }
}

void chum_shell_attract_step(game_state *demo, int scene, uint32_t tick)
{
    static const int walk[][2] = {
        {1, 0}, {1, 0}, {0, 1}, {1, 0}, {0, -1}, {-1, 0}, {0, 1}, {1, 0}
    };
    if (!demo) return;
    switch (scene) {
    case 0: {
        uint32_t leg = (tick / 34u) % (uint32_t)(sizeof walk / sizeof walk[0]);
        if (tick % 34u == 0u) {
            (void)game_set_movement_input(demo, 0, 0, false);
            (void)game_set_movement_input(demo, walk[leg][0], walk[leg][1],
                                          true);
        }
        break;
    }
    case 1:
        if (demo->mode != GAME_MODE_ENCOUNTER) {
            /* The crew won; stage the next wave so the reel stays in
               the fight for its whole slot. */
            if (demo->mode == GAME_MODE_WORLD)
                (void)game_begin_encounter(demo);
            break;
        }
        demo->combat_paused = 0;
        if (tick % 75u == 30u)
            (void)game_tactical_action(demo, CHUM_ACTION_FIRE);
        else if (tick % 150u == 65u)
            (void)game_tactical_action(demo, CHUM_ACTION_SWITCH);
        else if (tick == 8u)
            (void)game_tactical_action(demo, CHUM_ACTION_COVER);
        break;
    case 2:
        if (demo->mode != GAME_MODE_MATRIX) break;
        if (tick % 40u == 20u) {
            static const int route[][2] = {
                {1, 0}, {1, 0}, {0, -1}, {1, 0}, {0, 1}, {-1, 0}
            };
            uint32_t step = (tick / 40u) % 6u;
            (void)game_move(demo, route[step][0], route[step][1]);
        } else if (tick % 80u == 50u) {
            (void)game_quick_action(demo, CHUM_QUICK_PROGRAM_SPOOF);
        }
        break;
    case 3:
        if (demo->mode != GAME_MODE_DIALOGUE) break;
        if (tick % 54u == 40u) (void)game_dialogue_select(demo, 1);
        break;
    case 4:
        if (demo->mode != GAME_MODE_CINEMATIC) break;
        if (tick > 0u && tick % 90u == 0u) {
            const chum_cinematic *cinematic =
                game_content_cinematic(demo->cinematic_id);
            if (cinematic &&
                (size_t)demo->cinematic_page + 1u <
                    cinematic->caption_count) {
                demo->cinematic_page++;
                demo->cinematic_elapsed_ticks = 0u;
                game_accessibility_reset_text(demo);
            }
        }
        break;
    default:
        break;
    }
}

static void attract_begin(chum_shell *shell, int scene)
{
    shell->attract_scene = scene;
    shell->attract_ticks = 0u;
    if (!shell->demo || !chum_shell_attract_prepare(shell->demo, scene)) {
        chum_shell_open_title(shell);
        return;
    }
}

/* ---- update ------------------------------------------------------------- */

void chum_shell_update(chum_shell *shell, const chum_settings *settings,
                       const game_state *game)
{
    bool reduced_motion =
        settings && settings->accessibility.reduced_motion;
    if (!shell) return;
    shell->ticks++;
    shell->screen_ticks++;
    if (shell->toast_ticks > 0u) shell->toast_ticks--;
    if (shell->wipe_ticks > 0u) shell->wipe_ticks--;
    if (shell->screen == CHUM_SHELL_TITLE) {
        shell->idle_ticks++;
        if (settings && settings->attract && shell->demo &&
            shell->idle_ticks >= CHUM_SHELL_ATTRACT_IDLE_TICKS) {
            set_screen(shell, CHUM_SHELL_ATTRACT);
            attract_begin(shell, 0);
        }
    } else if (shell->screen == CHUM_SHELL_ATTRACT) {
        if (shell->demo) {
            chum_shell_attract_step(shell->demo, shell->attract_scene,
                                    shell->attract_ticks);
            game_update(shell->demo);
        }
        shell->attract_ticks++;
        if (shell->attract_ticks >= CHUM_SHELL_ATTRACT_SCENE_TICKS) {
            int next = shell->attract_scene + 1;
            if (next >= CHUM_SHELL_ATTRACT_SCENES) {
                /* One full reel, then the title again. */
                chum_shell_open_title(shell);
                shell->idle_ticks = CHUM_SHELL_ATTRACT_IDLE_TICKS / 2u;
            } else {
                attract_begin(shell, next);
            }
        }
    }
    if (game && shell->screen == CHUM_SHELL_NONE) {
        if (!shell->wipe_primed) {
            shell->wipe_primed = true;
            shell->wipe_from_mode = (int)game->mode;
            shell->wipe_ticks = reduced_motion ? 0u : CHUM_SHELL_WIPE_TICKS;
        } else if ((int)game->mode != shell->wipe_from_mode) {
            shell->wipe_from_mode = (int)game->mode;
            shell->wipe_ticks = reduced_motion ? 0u : CHUM_SHELL_WIPE_TICKS;
        }
        shell->help_mode = game->mode;
    }
    if (reduced_motion) shell->wipe_ticks = 0u;
}
