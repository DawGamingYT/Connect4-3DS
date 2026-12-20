#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <malloc.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#define SOC_ALIGN      0x1000
#define SOC_BUFFERSIZE 0x100000
#define COLS           7
#define ROWS           6

static u32 *SOC_buffer = NULL;
int sock = -1;
bool netConnected = false;

int board[ROWS][COLS]; // 0=vide, 1=Rouge (Joueur), 2=Jaune (Bot ou Adversaire)
int mode = 0;          // 0=Menu, 1=Solo Bot, 2=Online Wi-Fi
int turn = 1;          // 1=Rouge, 2=Jaune
int winner = 0;        // 0=En cours, 1=Rouge gagne, 2=Jaune gagne, 3=Egalite
int cursorCol = 3;
int botTimer = 0;

char myNick[24]   = "C4_3DS";
char oppNick[24]  = "";
char status[64]   = "Choose Solo or Online Wi-Fi";
char rxBuf[1024];
int  rxLen = 0;

void resetBoard(int startTurn) {
    memset(board, 0, sizeof(board));
    turn = startTurn;
    winner = 0;
    botTimer = 0;
}

bool checkWin(int p) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            if (board[r][c] != p) continue;
            if (c + 3 < COLS && board[r][c+1]==p && board[r][c+2]==p && board[r][c+3]==p) return true;
            if (r + 3 < ROWS && board[r+1][c]==p && board[r+2][c]==p && board[r+3][c]==p) return true;
            if (r + 3 < ROWS && c + 3 < COLS && board[r+1][c+1]==p && board[r+2][c+2]==p && board[r+3][c+3]==p) return true;
            if (r - 3 >= 0 && c + 3 < COLS && board[r-1][c+1]==p && board[r-2][c+2]==p && board[r-3][c+3]==p) return true;
        }
    }
    return false;
}

bool isBoardFull(void) {
    for (int c = 0; c < COLS; c++) if (board[0][c] == 0) return false;
    return true;
}

bool dropPiece(int col, int player) {
    if (col < 0 || col >= COLS || winner != 0) return false;
    for (int r = ROWS - 1; r >= 0; r--) {
        if (board[r][col] == 0) {
            board[r][col] = player;
            if (checkWin(player)) winner = player;
            else if (isBoardFull()) winner = 3;
            else turn = (player == 1) ? 2 : 1;
            return true;
        }
    }
    return false;
}
int chooseBotMove(void) {
    // 1. Coup gagnant pour le bot (2)
    for (int c = 0; c < COLS; c++) {
        for (int r = ROWS - 1; r >= 0; r--) {
            if (board[r][c] == 0) {
                board[r][c] = 2;
                bool w = checkWin(2);
                board[r][c] = 0;
                if (w) return c;
                break;
            }
        }
    }
    // 2. Bloquer le joueur (1)
    for (int c = 0; c < COLS; c++) {
        for (int r = ROWS - 1; r >= 0; r--) {
            if (board[r][c] == 0) {
                board[r][c] = 1;
                bool w = checkWin(1);
                board[r][c] = 0;
                if (w) return c;
                break;
            }
        }
    }
    // 3. Préférer le centre ou aléatoire valide
    int pref[7] = {3, 2, 4, 1, 5, 0, 6};
    for (int i = 0; i < 7; i++) {
        if (board[0][pref[i]] == 0 && (rand() % 3 != 0)) return pref[i];
    }
    for (int i = 0; i < 7; i++) if (board[0][pref[i]] == 0) return pref[i];
    return 0;
}

void sendRaw(const char* cmd) {
    if (sock < 0) return;
    char out[256];
    snprintf(out, sizeof(out), "%s\r\n", cmd);
    send(sock, out, strlen(out), 0);
}

void disconnectOnline(void) {
    if (sock >= 0) {
        sendRaw("QUIT :Bye");
        close(sock);
        sock = -1;
    }
    netConnected = false;
    oppNick[0] = '\0';
    rxLen = 0;
}

void startOnline(void) {
    disconnectOnline();
    mode = 2;
    resetBoard(1);
    snprintf(status, sizeof(status), "Connecting Wi-Fi...");

    struct hostent* he = gethostbyname("irc.libera.chat");
    if (!he) { snprintf(status, sizeof(status), "Wi-Fi / DNS Error"); return; }

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { snprintf(status, sizeof(status), "Socket Error"); return; }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(6667);
    memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);

    if (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        snprintf(status, sizeof(status), "Server Unreachable");
        close(sock); sock = -1; return;
    }

    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);

    char cmd[128];
    snprintf(cmd, sizeof(cmd), "NICK %s", myNick); sendRaw(cmd);
    snprintf(cmd, sizeof(cmd), "USER %s 0 * :Connect4-3DS", myNick); sendRaw(cmd);
    sendRaw("JOIN #connect4-3ds");

    netConnected = true;
    snprintf(status, sizeof(status), "Searching opponent...");
}

void handleNetLine(char* line) {
    if (strncmp(line, "PING ", 5) == 0) {
        char pong[128]; snprintf(pong, sizeof(pong), "PONG %s", line + 5);
        sendRaw(pong); return;
    }
    if (strstr(line, " 001 ")) {
        sendRaw("JOIN #connect4-3ds");
        sendRaw("PRIVMSG #connect4-3ds :C4_HELLO");
        return;
    }
    char* priv = strstr(line, " PRIVMSG #connect4-3ds :");
    if (priv && line[0] == ':') {
        char sender[24] = "";
        char* bang = strchr(line + 1, '!');
        if (bang && (bang - (line + 1)) < 23) {
            int n = bang - (line + 1);
            strncpy(sender, line + 1, n); sender[n] = '\0';
        }
        if (strcmp(sender, myNick) == 0) return;
        char* msg = priv + 24;

        if (strncmp(msg, "C4_HELLO", 8) == 0) {
            strncpy(oppNick, sender, 23);
            resetBoard(1); // Celui qui répond joue en premier (Rouge)
            snprintf(status, sizeof(status), "VS %s (Your Turn!)", oppNick);
            sendRaw("PRIVMSG #connect4-3ds :C4_ACCEPT");
        } else if (strncmp(msg, "C4_ACCEPT", 9) == 0) {
            strncpy(oppNick, sender, 23);
            resetBoard(2); // L'autre joue en premier (Jaune)
            snprintf(status, sizeof(status), "VS %s (Opponent Turn)", oppNick);
        } else if (strncmp(msg, "C4_MOVE ", 8) == 0) {
            int col = atoi(msg + 8);
            if (turn == 2 && dropPiece(col, 2)) {
                if (winner == 2) snprintf(status, sizeof(status), "%s Wins!", oppNick);
                else if (winner == 3) snprintf(status, sizeof(status), "Draw Game!");
                else snprintf(status, sizeof(status), "VS %s (Your Turn!)", oppNick);
            }
        } else if (strncmp(msg, "C4_RESET", 8) == 0) {
            resetBoard(2);
            snprintf(status, sizeof(status), "Rematch! Opponent Turn");
        }
    }
}

void pollOnline(void) {
    if (mode != 2 || !netConnected || sock < 0) return;
    char tmp[256];
    int n = recv(sock, tmp, sizeof(tmp) - 1, 0);
    if (n > 0) {
        for (int i = 0; i < n; i++) {
            if (tmp[i] == '\r') continue;
            if (tmp[i] == '\n') {
                rxBuf[rxLen] = '\0';
                if (rxLen > 0) handleNetLine(rxBuf);
                rxLen = 0;
            } else if (rxLen < (int)sizeof(rxBuf) - 1) rxBuf[rxLen++] = tmp[i];
        }
    }
}
int main(int argc, char* argv[]) {
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();

    SOC_buffer = (u32*)memalign(SOC_ALIGN, SOC_BUFFERSIZE);
    if (SOC_buffer) socInit(SOC_buffer, SOC_BUFFERSIZE);

    srand(osGetTime());
    snprintf(myNick, sizeof(myNick), "C4_%03d", (int)(rand() % 1000));
    resetBoard(1);

    C3D_RenderTarget* top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget* bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    C2D_TextBuf dynBuf = C2D_TextBufNew(2048);

    u32 cBg     = C2D_Color32(20, 24, 34, 255);
    u32 cBoard  = C2D_Color32(30, 85, 195, 255);
    u32 cHole   = C2D_Color32(16, 20, 30, 255);
    u32 cRed    = C2D_Color32(235, 55, 65, 255);
    u32 cYellow = C2D_Color32(245, 205, 40, 255);
    u32 cGreen  = C2D_Color32(34, 165, 95, 255);
    u32 cPurple = C2D_Color32(125, 75, 195, 255);
    u32 cWhite  = C2D_Color32(255, 255, 255, 255);

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        touchPosition tc;
        hidTouchRead(&tc);

        if (kDown & KEY_START) break;
        pollOnline();

        // Tour du Bot en mode Solo
        if (mode == 1 && winner == 0 && turn == 2) {
            if (++botTimer >= 25) {
                botTimer = 0;
                int bc = chooseBotMove();
                dropPiece(bc, 2);
                if (winner == 2) snprintf(status, sizeof(status), "Bot Wins!");
                else if (winner == 3) snprintf(status, sizeof(status), "Draw Game!");
                else snprintf(status, sizeof(status), "Your Turn (Red)");
            }
        }

        // Contrôles Boutons
        if (mode > 0 && winner == 0 && turn == 1) {
            if (kDown & KEY_LEFT)  cursorCol = (cursorCol + 6) % 7;
            if (kDown & KEY_RIGHT) cursorCol = (cursorCol + 1) % 7;
            if (kDown & KEY_A) {
                if (mode == 1 || oppNick[0] != '\0') {
                    if (dropPiece(cursorCol, 1)) {
                        if (mode == 2) {
                            char m[64]; snprintf(m, sizeof(m), "PRIVMSG #connect4-3ds :C4_MOVE %d", cursorCol);
                            sendRaw(m);
                        }
                        if (winner == 1) snprintf(status, sizeof(status), "You Win!");
                        else if (winner == 3) snprintf(status, sizeof(status), "Draw Game!");
                        else snprintf(status, sizeof(status), (mode == 1) ? "Bot Thinking..." : "Opponent Turn...");
                    }
                }
            }
        }

        // Contrôles Tactiles
        if (kDown & KEY_TOUCH) {
            if (mode == 0) {
                if (tc.px >= 30 && tc.px <= 290 && tc.py >= 65 && tc.py <= 115) {
                    mode = 1; resetBoard(1); snprintf(status, sizeof(status), "Solo vs Bot - Your Turn!");
                } else if (tc.px >= 30 && tc.px <= 290 && tc.py >= 130 && tc.py <= 180) {
                    startOnline();
                }
            } else {
                // Clic sur une des 7 colonnes tactiles (x: 12..308, y: 45..175)
                if (tc.px >= 12 && tc.px <= 308 && tc.py >= 45 && tc.py <= 175 && winner == 0 && turn == 1) {
                    int col = (tc.px - 12) / 42;
                    if (col >= 0 && col < 7 && (mode == 1 || oppNick[0] != '\0')) {
                        cursorCol = col;
                        if (dropPiece(col, 1)) {
                            if (mode == 2) {
                                char m[64]; snprintf(m, sizeof(m), "PRIVMSG #connect4-3ds :C4_MOVE %d", col);
                                sendRaw(m);
                            }
                            if (winner == 1) snprintf(status, sizeof(status), "You Win!");
                            else if (winner == 3) snprintf(status, sizeof(status), "Draw Game!");
                            else snprintf(status, sizeof(status), (mode == 1) ? "Bot Thinking..." : "Opponent Turn...");
                        }
                    }
                }
                // Bouton REMATCH (x: 20..150, y: 190..228)
                else if (tc.px >= 20 && tc.px <= 150 && tc.py >= 190 && tc.py <= 228) {
                    resetBoard(1);
                    if (mode == 2 && netConnected) {
                        sendRaw("PRIVMSG #connect4-3ds :C4_RESET");
                        snprintf(status, sizeof(status), "Rematch! Your Turn");
                    } else snprintf(status, sizeof(status), "Your Turn (Red)");
                }
                // Bouton MENU (x: 170..300, y: 190..228)
                else if (tc.px >= 170 && tc.px <= 300 && tc.py >= 190 && tc.py <= 228) {
                    disconnectOnline();
                    mode = 0;
                    snprintf(status, sizeof(status), "Choose Solo or Online Wi-Fi");
                }
            }
        }

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TextBufClear(dynBuf);

        // --- ÉCRAN DU HAUT (PLATEAU 7x6) ---
        C2D_TargetClear(top, cBg);
        C2D_SceneBegin(top);

        C2D_Text tTop;
        C2D_TextParse(&tTop, dynBuf, status);
        C2D_TextOptimize(&tTop);
        C2D_DrawText(&tTop, C2D_WithColor | C2D_AlignCenter, 200.0f, 8.0f, 0.5f, 0.55f, 0.55f, cWhite);

        float bx = 81.0f, by = 34.0f, cell = 34.0f;
        if (mode > 0 && winner == 0 && turn == 1) {
            C2D_DrawCircleSolid(bx + cursorCol * cell + 17.0f, 27.0f, 0, 7.0f, cRed);
        }

        C2D_DrawRectSolid(bx - 4, by - 4, 0, COLS * cell + 8, ROWS * cell + 8, cBoard);
        for (int r = 0; r < ROWS; r++) {
            for (int c = 0; c < COLS; c++) {
                float cx = bx + c * cell + 17.0f;
                float cy = by + r * cell + 17.0f;
                u32 col = (board[r][c] == 1) ? cRed : (board[r][c] == 2) ? cYellow : cHole;
                C2D_DrawCircleSolid(cx, cy, 0, 13.0f, col);
            }
        }

        // --- ÉCRAN TACTILE DU BAS ---
        C2D_TargetClear(bot, cBg);
        C2D_SceneBegin(bot);

        if (mode == 0) {
            C2D_Text tTitle, tSolo, tOnline, tSub;
            C2D_TextParse(&tTitle, dynBuf, "Connect4-3DS");
            C2D_TextParse(&tSolo, dynBuf, "VS BOT (SOLO)");
            C2D_TextParse(&tOnline, dynBuf, "PLAY ONLINE (WI-FI)");
            C2D_TextParse(&tSub, dynBuf, "Press START to exit");
            C2D_TextOptimize(&tTitle); C2D_TextOptimize(&tSolo); C2D_TextOptimize(&tOnline); C2D_TextOptimize(&tSub);

            C2D_DrawText(&tTitle, C2D_WithColor | C2D_AlignCenter, 160.0f, 22.0f, 0.5f, 0.85f, 0.85f, cYellow);
            C2D_DrawRectSolid(30, 65, 0, 260, 50, cGreen);
            C2D_DrawText(&tSolo, C2D_WithColor | C2D_AlignCenter, 160.0f, 80.0f, 0.5f, 0.65f, 0.65f, cWhite);
            C2D_DrawRectSolid(30, 130, 0, 260, 50, cPurple);
            C2D_DrawText(&tOnline, C2D_WithColor | C2D_AlignCenter, 160.0f, 145.0f, 0.5f, 0.65f, 0.65f, cWhite);
            C2D_DrawText(&tSub, C2D_WithColor | C2D_AlignCenter, 160.0f, 205.0f, 0.5f, 0.45f, 0.45f, C2D_Color32(150,160,180,255));
        } else {
            C2D_Text tHint, tRe, tMn;
            C2D_TextParse(&tHint, dynBuf, "Tap a column below to drop your disc!");
            C2D_TextParse(&tRe, dynBuf, "REMATCH");
            C2D_TextParse(&tMn, dynBuf, "MENU");
            C2D_TextOptimize(&tHint); C2D_TextOptimize(&tRe); C2D_TextOptimize(&tMn);

            C2D_DrawText(&tHint, C2D_WithColor | C2D_AlignCenter, 160.0f, 16.0f, 0.5f, 0.48f, 0.48f, cWhite);

            for (int c = 0; c < 7; c++) {
                float cx = 12.0f + c * 42.0f;
                C2D_DrawRectSolid(cx, 45, 0, 38, 130, (c == cursorCol) ? cBoard : C2D_Color32(36, 44, 62, 255));
                char num[2] = {'1' + c, '\0'};
                C2D_Text tN; C2D_TextParse(&tN, dynBuf, num); C2D_TextOptimize(&tN);
                C2D_DrawText(&tN, C2D_WithColor | C2D_AlignCenter, cx + 19.0f, 100.0f, 0.5f, 0.65f, 0.65f, cWhite);
            }

            C2D_DrawRectSolid(20, 190, 0, 130, 38, cGreen);
            C2D_DrawText(&tRe, C2D_WithColor | C2D_AlignCenter, 85.0f, 200.0f, 0.5f, 0.55f, 0.55f, cWhite);
            C2D_DrawRectSolid(170, 190, 0, 130, 38, cRed);
            C2D_DrawText(&tMn, C2D_WithColor | C2D_AlignCenter, 235.0f, 200.0f, 0.5f, 0.55f, 0.55f, cWhite);
        }

        C3D_FrameEnd(0);
    }

    disconnectOnline();
    if (SOC_buffer) { socExit(); free(SOC_buffer); }
    C2D_TextBufDelete(dynBuf);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
