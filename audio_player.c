

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdarg.h>

#define DATE_LEN 20
#define LINE_LEN 256

typedef struct {
    char username[64];
    char password[64];
} Credential;

typedef struct {
    char timestamp[DATE_LEN];
    char username[64];
    int played_seconds; /* how many seconds played in this event */
    int partial; /* 0 = full play, 1 = partial */
} PlayHistory;

typedef struct PlayHistoryNode {
    PlayHistory history;
    struct PlayHistoryNode *next;
} PlayHistoryNode;

typedef struct {
    char id[32];       /* unique id */
    char title[128];
    char artist[128];
    int duration;      /* seconds */
    int play_count;
    int liked;         /* 0/1 */
    PlayHistoryNode *history_head;
} Song;

typedef struct SongNode {
    Song song;
    struct SongNode *next;
} SongNode;

typedef struct {
    char user_id[64];
    char name[64];
} User;

typedef struct UserNode {
    User user;
    struct UserNode *next;
} UserNode;

typedef struct CredentialNode {
    Credential cred;
    struct CredentialNode *next;
} CredentialNode;

/* for playlist queue */
typedef struct PlaylistNode {
    Song *song;
    struct PlaylistNode *next;
} PlaylistNode;

/* for undo stack */
typedef struct {
    char action[32]; /* "play" or "like" */
    char song_id[32];
} Action;

typedef struct ActionNode {
    Action action;
    struct ActionNode *next;
} ActionNode;

/* global linked lists */
SongNode *songs_head = NULL;
UserNode *users_head = NULL;
CredentialNode *creds_head = NULL;
PlaylistNode *playlist_head = NULL;
PlaylistNode *playlist_tail = NULL;
ActionNode *undo_head = NULL;

/* log file */
FILE *logfp = NULL;

/* helpers */
static void current_ts(char *out, size_t n) {
    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    snprintf(out, n, "%04d-%02d-%02d %02d:%02d:%02d",
             tm.tm_year+1900, tm.tm_mon+1, tm.tm_mday,
             tm.tm_hour, tm.tm_min, tm.tm_sec);
}

static void log_printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    if (logfp) {
        vfprintf(logfp, fmt, ap);
        fprintf(logfp, "\n");
        fflush(logfp);
    }
    vprintf(fmt, ap);
    printf("\n");
    va_end(ap);
}

/* song history helpers */
static void add_song_history(Song *s, const char *username, int seconds, int partial) {
    PlayHistoryNode *new_node = malloc(sizeof(PlayHistoryNode));
    if (!new_node) { perror("malloc history node"); exit(1); }
    current_ts(new_node->history.timestamp, sizeof(new_node->history.timestamp));
    strncpy(new_node->history.username, username, sizeof(new_node->history.username)-1);
    new_node->history.played_seconds = seconds;
    new_node->history.partial = partial;
    new_node->next = s->history_head;
    s->history_head = new_node;
}

/* load / save credentials */
static void save_credentials_to_file() {
    FILE *f = fopen("credentials.txt", "w");
    if (!f) { perror("fopen credentials.txt"); return; }
    CredentialNode *curr = creds_head;
    while (curr) {
        fprintf(f, "%s:%s\n", curr->cred.username, curr->cred.password);
        curr = curr->next;
    }
    fclose(f);
}

static void load_credentials_from_file() {
    FILE *f = fopen("credentials.txt", "r");
    if (!f) return;
    char line[LINE_LEN];
    while (fgets(line, sizeof(line), f)) {
        char *p = strchr(line, '\n'); if (p) *p = '\0';
        char *sep = strchr(line, ':');
        if (!sep) continue;
        *sep = '\0';
        CredentialNode *new_node = malloc(sizeof(CredentialNode));
        if (!new_node) { perror("malloc cred node"); exit(1); }
        memset(new_node, 0, sizeof(CredentialNode));
        strncpy(new_node->cred.username, line, sizeof(new_node->cred.username)-1);
        strncpy(new_node->cred.password, sep+1, sizeof(new_node->cred.password)-1);
        new_node->next = creds_head;
        creds_head = new_node;
    }
    fclose(f);
}

/* user management */
static int register_user(const char *username, const char *password, const char *name) {
    CredentialNode *curr = creds_head;
    while (curr) {
        if (strcmp(curr->cred.username, username) == 0) return 0;
        curr = curr->next;
    }
    CredentialNode *new_cred = malloc(sizeof(CredentialNode));
    if (!new_cred) { perror("malloc cred node"); exit(1); }
    memset(new_cred, 0, sizeof(CredentialNode));
    strncpy(new_cred->cred.username, username, sizeof(new_cred->cred.username)-1);
    strncpy(new_cred->cred.password, password, sizeof(new_cred->cred.password)-1);
    new_cred->next = creds_head;
    creds_head = new_cred;
    save_credentials_to_file();

    UserNode *new_user = malloc(sizeof(UserNode));
    if (!new_user) { perror("malloc user node"); exit(1); }
    memset(new_user, 0, sizeof(UserNode));
    strncpy(new_user->user.user_id, username, sizeof(new_user->user.user_id)-1);
    strncpy(new_user->user.name, name, sizeof(new_user->user.name)-1);
    new_user->next = users_head;
    users_head = new_user;
    return 1;
}

static int authenticate(const char *username, const char *password) {
    CredentialNode *curr = creds_head;
    while (curr) {
        if (strcmp(curr->cred.username, username) == 0 && strcmp(curr->cred.password, password) == 0) return 1;
        curr = curr->next;
    }
    return 0;
}

/* song operations */
static Song* find_song_by_id(const char *id) {
    SongNode *curr = songs_head;
    while (curr) {
        if (strcmp(curr->song.id, id) == 0) return &curr->song;
        curr = curr->next;
    }
    return NULL;
}

static void add_song(const char *id, const char *title, const char *artist, int duration) {
    SongNode *new_node = malloc(sizeof(SongNode));
    if (!new_node) { perror("malloc song node"); exit(1); }
    memset(&new_node->song, 0, sizeof(Song));
    strncpy(new_node->song.id, id, sizeof(new_node->song.id)-1);
    strncpy(new_node->song.title, title, sizeof(new_node->song.title)-1);
    strncpy(new_node->song.artist, artist, sizeof(new_node->song.artist)-1);
    new_node->song.duration = duration;
    new_node->song.play_count = 0;
    new_node->song.liked = 0;
    new_node->song.history_head = NULL;
    new_node->next = songs_head;
    songs_head = new_node;
}

/* list songs */
static void list_all_songs() {
    log_printf("All songs:");
    SongNode *curr = songs_head;
    while (curr) {
        Song *s = &curr->song;
        int mins = s->duration / 60;
        int secs = s->duration % 60;
        log_printf("  ID:%s | %s - %s [%d:%02d] plays:%d liked:%s", s->id, s->artist, s->title, mins, secs, s->play_count, s->liked ? "yes":"no");
        curr = curr->next;
    }
}

/* play song (simulate) */
static void play_song(const char *username, const char *id, int simulate_seconds_override) {
    Song *s = find_song_by_id(id);
    if (!s) { log_printf("Song not found: %s", id); return; }
    int play_sec = (simulate_seconds_override>0) ? simulate_seconds_override : s->duration;
    s->play_count += 1;
    add_song_history(s, username, play_sec, 0);
    log_printf("%s played '%s' by %s for %d seconds (full:%s)", username, s->title, s->artist, play_sec, simulate_seconds_override>0?"partial":"full");
}

/* repeat mode: play same song N times */
static void repeat_song(const char *username, const char *id, int times) {
    Song *s = find_song_by_id(id);
    if (!s) { log_printf("Song not found: %s", id); return; }
    for (int i=0;i<times;i++) {
        play_song(username, id, 0);
    }
    log_printf("Repeated %d times: %s - %s", times, s->artist, s->title);
}

/* like/unlike */
static void toggle_like_song(const char *id) {
    Song *s = find_song_by_id(id);
    if (!s) { log_printf("Song not found: %s", id); return; }
    s->liked = !s->liked;
    log_printf("Song %s liked:%s", s->title, s->liked?"yes":"no");
}

/* total time played across all songs */
static int total_time_played_seconds() {
    int total = 0;
    SongNode *curr = songs_head;
    while (curr) {
        Song *s = &curr->song;
        PlayHistoryNode *h_curr = s->history_head;
        while (h_curr) {
            total += h_curr->history.played_seconds;
            h_curr = h_curr->next;
        }
        curr = curr->next;
    }
    return total;
}

/* most played song(s) */
static void show_most_played() {
    int best = 0;
    SongNode *curr = songs_head;
    while (curr) {
        if (curr->song.play_count > best) best = curr->song.play_count;
        curr = curr->next;
    }
    if (best == 0) { log_printf("No plays recorded yet."); return; }
    log_printf("Most played (count=%d):", best);
    curr = songs_head;
    while (curr) {
        if (curr->song.play_count == best) {
            log_printf("  %s - %s (ID:%s)", curr->song.artist, curr->song.title, curr->song.id);
        }
        curr = curr->next;
    }
}

/* show liked songs */
static void show_liked_songs() {
    log_printf("Liked songs:");
    int found = 0;
    SongNode *curr = songs_head;
    while (curr) {
        if (curr->song.liked) {
            log_printf("  %s - %s (ID:%s) plays:%d", curr->song.artist, curr->song.title, curr->song.id, curr->song.play_count);
            found = 1;
        }
        curr = curr->next;
    }
    if (!found) log_printf("  (none)");
}

/* show history for a song */
static void show_song_history(const char *id) {
    Song *s = find_song_by_id(id);
    if (!s) { log_printf("Song not found: %s", id); return; }
    log_printf("History for %s - %s:", s->artist, s->title);
    if (!s->history_head) { log_printf("  (no history)"); return; }
    PlayHistoryNode *curr = s->history_head;
    while (curr) {
        PlayHistory *h = &curr->history;
        log_printf("  %s | user:%s | seconds:%d | partial:%s", h->timestamp, h->username, h->played_seconds, h->partial ? "yes":"no");
        curr = curr->next;
    }
}

/* save session summary to player_output.txt (already appended during run via log_printf) */
static void save_session_summary() {
    log_printf("Session summary saved to player_output.txt");
}

/* sample data population */
static void populate_sample_data() {
    add_song("S001", "Bohemian Rhapsody", "Queen", 354);
    add_song("S002", "Shape of You", "Ed Sheeran", 263);
    add_song("S003", "Blinding Lights", "The Weeknd", 200);
    add_song("S004", "Hotel California", "Eagles", 391);
    add_song("S005", "Stairway to Heaven", "Led Zeppelin", 482);

    register_user("aditya", "password123", "Aditya");
    register_user("riya", "pass456", "Riya");
}

/* CLI menu */
static void menu_loop(const char *logged_user) {
    char cmd[LINE_LEN];
    while (1) {
        printf("\nCommands:\n");
        printf("  list                - list all songs\n");
        printf("  play <ID> [sec]     - play a song (optional seconds for partial play)\n");
        printf("  repeat <ID> <N>     - repeat song N times\n");
        printf("  like <ID>           - toggle like\n");
        printf("  history <ID>        - show song history\n");
        printf("  liked               - show liked songs\n");
        printf("  mostplayed          - show most played\n");
        printf("  total               - show total time played\n");
        printf("  logout              - logout and exit\n");
        printf("  exit                - exit program\n");
        printf("Enter command: ");
        if (!fgets(cmd, sizeof(cmd), stdin)) break;
        char *p = strchr(cmd, '\n'); if (p) *p = '\0';
        if (strlen(cmd) == 0) continue;

        char action[64]; action[0]=0;
        char arg1[128]; arg1[0]=0;
        char arg2[128]; arg2[0]=0;
        int num = sscanf(cmd, "%63s %127s %127s", action, arg1, arg2);
        if (strcmp(action, "list") == 0) {
            list_all_songs();
        } else if (strcmp(action, "play") == 0) {
            if (num < 2) { log_printf("Usage: play <ID> [seconds]"); continue; }
            int secs = 0;
            if (num == 3) secs = atoi(arg2);
            play_song(logged_user, arg1, secs);
        } else if (strcmp(action, "repeat") == 0) {
            if (num < 3) { log_printf("Usage: repeat <ID> <N>"); continue; }
            int times = atoi(arg2);
            if (times <= 0) { log_printf("N must be > 0"); continue; }
            repeat_song(logged_user, arg1, times);
        } else if (strcmp(action, "like") == 0) {
            if (num < 2) { log_printf("Usage: like <ID>"); continue; }
            toggle_like_song(arg1);
        } else if (strcmp(action, "history") == 0) {
            if (num < 2) { log_printf("Usage: history <ID>"); continue; }
            show_song_history(arg1);
        } else if (strcmp(action, "liked") == 0) {
            show_liked_songs();
        } else if (strcmp(action, "mostplayed") == 0) {
            show_most_played();
        } else if (strcmp(action, "total") == 0) {
            int tot = total_time_played_seconds();
            int h = tot / 3600; int m = (tot % 3600)/60; int s = tot % 60;
            log_printf("Total time played across all songs: %02d:%02d:%02d (hh:mm:ss) = %d seconds", h, m, s, tot);
        } else if (strcmp(action, "logout") == 0) {
            log_printf("User %s logged out.", logged_user);
            break;
        } else if (strcmp(action, "exit") == 0) {
            log_printf("Exiting program.");
            exit(0);
        } else {
            log_printf("Unknown command: %s", action);
        }
    }
}

int main(void) {
    /* open log file (append) */
    logfp = fopen("player_output.txt", "a");
    if (!logfp) { perror("fopen player_output.txt"); return 1; }
    log_printf("=== Audio Player Session Start ===");
    load_credentials_from_file();
    populate_sample_data();

    /* simple auth flow */
    char username[64], password[64], name[64];
    while (1) {
        printf("\n1) login  2) register  3) exit\nChoose: ");
        int choice = 0;
        if (scanf("%d%*c", &choice) != 1) { clearerr(stdin); break; }
        if (choice == 1) {
            printf("username: "); if (!fgets(username, sizeof(username), stdin)) break;
            if (username[strlen(username)-1]=='\n') username[strlen(username)-1]=0;
            printf("password: "); if (!fgets(password, sizeof(password), stdin)) break;
            if (password[strlen(password)-1]=='\n') password[strlen(password)-1]=0;
            if (authenticate(username, password)) {
                log_printf("User %s logged in.", username);
                menu_loop(username);
                break;
            } else {
                log_printf("Authentication failed.");
            }
        } else if (choice == 2) {
            printf("choose username: "); if (!fgets(username, sizeof(username), stdin)) break;
            if (username[strlen(username)-1]=='\n') username[strlen(username)-1]=0;
            printf("choose password: "); if (!fgets(password, sizeof(password), stdin)) break;
            if (password[strlen(password)-1]=='\n') password[strlen(password)-1]=0;
            printf("your name: "); if (!fgets(name, sizeof(name), stdin)) break;
            if (name[strlen(name)-1]=='\n') name[strlen(name)-1]=0;
            if (register_user(username, password, name)) {
                log_printf("User %s registered.", username);
            } else {
                log_printf("Registration failed: username exists.");
            }
        } else {
            log_printf("Exiting.");
            break;
        }
    }

    save_session_summary();
    log_printf("=== Audio Player Session End ===\n");
    fclose(logfp);
    return 0;
}
