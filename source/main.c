#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_FILE_SIZE (256 * 1024)
#define MAX_LINES 2000
#define SCREEN_COLS 50
#define SCREEN_ROWS 28

char *lines[MAX_LINES];
int total_lines = 0;
char page_title[64] = "3DS HTML Viewer";

void add_line(const char *str) {
    if (total_lines '; *p += 3; }
    else if (strncmp(*p, "&quot;", 6) == 0) { out[(*out_idx)++] = '"'; *p += 5; }
    else if (strncmp(*p, "&nbsp;", 6) == 0) { out[(*out_idx)++] = ' '; *p += 5; }
    else { out[(*out_idx)++] = **p; }
}

void parse_html(const char *html) {
    char line_buf[512];
    int idx = 0;
    bool in_script_or_style = false;
    bool in_title = false;
    int title_idx = 0;

    memset(line_buf, 0, sizeof(line_buf));

    for (const char *p = html; *p != '\0'; p++) {
        if (*p == '<') {
            const char *end = strchr(p, '>');
            if (!end) break;

            int tag_len = end - p - 1;
            char tag[64] = {0};
            if (tag_len > 0 && tag_len < 63) {
                for (int i = 0; i < tag_len; i++) tag[i] = tolower((unsigned char)p[i + 1]);
            }

            if (strncmp(tag, "script", 6) == 0 || strncmp(tag, "style", 5) == 0) {
                in_script_or_style = true;
            } else if (strncmp(tag, "/script", 7) == 0 || strncmp(tag, "/style", 6) == 0) {
                in_script_or_style = false;
            } else if (strncmp(tag, "title", 5) == 0) {
                in_title = true;
                title_idx = 0;
            } else if (strncmp(tag, "/title", 6) == 0) {
                in_title = false;
                page_title[title_idx] = '\0';
            } else if (!in_script_or_style) {
                if (strncmp(tag, "br", 2) == 0 || strcmp(tag, "/p") == 0 ||
                    strcmp(tag, "/div") == 0 || strcmp(tag, "/h1") == 0 ||
                    strcmp(tag, "/h2") == 0 || strcmp(tag, "/h3") == 0 ||
                    strcmp(tag, "/li") == 0) {
                    if (idx > 0) {
                        line_buf[idx] = '\0';
                        add_line(line_buf);
                        idx = 0;
                    }
                    if (tag[0] == '/' && (tag[1] == 'p' || tag[1] == 'h')) {
                        add_line("");
                    }
                } else if (strncmp(tag, "h1", 2) == 0 || strncmp(tag, "h2", 2) == 0 || strncmp(tag, "h3", 2) == 0) {
                    if (idx > 0) { line_buf[idx] = '\0'; add_line(line_buf); idx = 0; }
                    strcpy(line_buf, "\x1b[36;1m# ");
                    idx = strlen(line_buf);
                } else if (strncmp(tag, "li", 2) == 0 && (tag[2] == '\0' || tag[2] == ' ')) {
                    if (idx > 0) { line_buf[idx] = '\0'; add_line(line_buf); idx = 0; }
                    strcpy(line_buf, " * ");
                    idx = 3;
                } else if (strncmp(tag, "hr", 2) == 0) {
                    if (idx > 0) { line_buf[idx] = '\0'; add_line(line_buf); idx = 0; }
                    add_line("--------------------------------------------------");
                } else if (strcmp(tag, "b") == 0 || strcmp(tag, "strong") == 0) {
                    strcpy(line_buf + idx, "\x1b[33;1m");
                    idx += 7;
                } else if (strcmp(tag, "/b") == 0 || strcmp(tag, "/strong") == 0 ||
                           strcmp(tag, "/h1") == 0 || strcmp(tag, "/h2") == 0 || strcmp(tag, "/h3") == 0) {
                    strcpy(line_buf + idx, "\x1b[0m");
                    idx += 4;
                }
            }
            p = end;
        } else if (!in_script_or_style) {
            if (in_title) {
                if (title_idx < 62 && *p != '\n' && *p != '\r') {
                    page_title[title_idx++] = *p;
                }
                continue;
            }
            if (*p == '\n' || *p == '\r' || *p == '\t') {
                if (idx > 0 && line_buf[idx - 1] != ' ') line_buf[idx++] = ' ';
            } else if (*p == '&') {
                decode_entity(&p, line_buf, &idx);
            } else {
                if (idx == 0 && *p == ' ') continue;
                line_buf[idx++] = *p;
            }

            if (idx >= SCREEN_COLS) {
                line_buf[idx] = '\0';
                add_line(line_buf);
                idx = 0;
            }
        }
    }
    if (idx > 0) {
        line_buf[idx] = '\0';
        add_line(line_buf);
    }
}

void load_html_file(const char *path) {
    for (int i = 0; i < total_lines; i++) free(lines[i]);
    total_lines = 0;

    FILE *f = fopen(path, "rb");
    if (!f) {
        add_line("\x1b[31;1mError: Could not open file!\x1b[0m");
        add_line("");
        add_line("Place an HTML file at:");
        add_line("  sdmc:/3ds/index.html");
        add_line("");
        add_line("Press Y to reload or START to exit.");
        return;
    }

    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (fsize > MAX_FILE_SIZE) fsize = MAX_FILE_SIZE;
    char *buf = malloc(fsize + 1);
    if (buf) {
        fread(buf, 1, fsize, f);
        buf[fsize] = '\0';
        parse_html(buf);
        free(buf);
    }
    fclose(f);
}

int main(int argc, char **argv) {
    gfxInitDefault();
    PrintConsole topScreen, bottomScreen;
    consoleInit(GFX_TOP, &topScreen);
    consoleInit(GFX_BOTTOM, &bottomScreen);

    const char *target_file = "sdmc:/3ds/index.html";
    load_html_file(target_file);

    int scroll = 0;
    bool redraw = true;

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        u32 kHeld = hidKeysHeld();

        if (kDown & KEY_START) break;

        if (kDown & KEY_Y) {
            scroll = 0;
            load_html_file(target_file);
            redraw = true;
        }

        if ((kDown & KEY_DOWN) || (kHeld & KEY_DDOWN)) {
            if (scroll + SCREEN_ROWS < total_lines) { scroll++; redraw = true; }
        }
        if ((kDown & KEY_UP) || (kHeld & KEY_DUP)) {
            if (scroll > 0) { scroll--; redraw = true; }
        }
        if (kDown & KEY_R) {
            scroll += SCREEN_ROWS;
            if (scroll > total_lines - SCREEN_ROWS) scroll = total_lines - SCREEN_ROWS;
            if (scroll < 0) scroll = 0;
            redraw = true;
        }
        if (kDown & KEY_L) {
            scroll -= SCREEN_ROWS;
            if (scroll < 0) scroll = 0;
            redraw = true;
        }

        if (redraw) {
            consoleSelect(&topScreen);
            consoleClear();
            printf("\x1b[44;37m %-48.48s \x1b[0m\n", page_title);
            for (int i = 0; i < SCREEN_ROWS; i++) {
                if (scroll + i < total_lines) {
                    printf("%s\x1b[0m\n", lines[scroll + i]);
                }
            }

            consoleSelect(&bottomScreen);
            consoleClear();
            printf("\x1b[2;2H\x1b[36;1m3DS HTML Viewer\x1b[0m");
            printf("\x1b[4;2HFile: %s", target_file);
            printf("\x1b[5;2HLine: %d / %d", scroll + 1, total_lines);
            printf("\x1b[8;2H\x1b[33mControls:\x1b[0m");
            printf("\x1b[10;2HD-Pad Up/Down : Scroll line");
            printf("\x1b[11;2HL / R         : Page Up/Down");
            printf("\x1b[12;2HY             : Reload HTML");
            printf("\x1b[13;2HSTART         : Exit");
            redraw = false;
        }

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    for (int i = 0; i < total_lines; i++) free(lines[i]);
    gfxExit();
    return 0;
}
