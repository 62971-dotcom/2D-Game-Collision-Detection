#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <ctime>
#include <cctype>

#ifdef _WIN32
  #include <conio.h>
  #include <windows.h>
#else
  #include <unistd.h>
  #include <termios.h>
  #include <fcntl.h>
  #include <cstdio>
#endif

using namespace std;

const int WIDTH = 45;
const int HEIGHT = 20;
const int GROUND = HEIGHT - 1;
const int BIRD_X = 10;
const int PIPE_WIDTH = 4;
const int GAP_HEIGHT = 6;

struct Pipe {
    int x;
    int gapY;
    bool scored;
};

void clearScreen() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void sleepMs(int ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    usleep(ms * 1000);
#endif
}

char getInput() {
#ifdef _WIN32
    if (_kbhit()) return tolower(_getch());
#else
    termios oldt, newt;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    int oldf = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);

    int ch = getchar();

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    fcntl(STDIN_FILENO, F_SETFL, oldf);
    if (ch != EOF) return tolower(ch);
#endif
    return 0;
}

bool boxesOverlap(int ax, int ay, int aw, int ah,
                  int bx, int by, int bw, int bh) {
    return (ax < bx + bw && bx < ax + aw &&
            ay < by + bh && by < ay + ah);
}

bool checkCrash(int birdY, vector<Pipe>& pipes) {
    if (birdY >= GROUND) return true;

    int birdW = 2;
    int birdH = 1;

    for (size_t i = 0; i < pipes.size(); i++) {
        Pipe p = pipes[i];

        bool hitTop = boxesOverlap(BIRD_X, birdY, birdW, birdH,
                                   p.x, 0, PIPE_WIDTH, p.gapY);

        int bottomY = p.gapY + GAP_HEIGHT;
        bool hitBottom = boxesOverlap(BIRD_X, birdY, birdW, birdH,
                                      p.x, bottomY, PIPE_WIDTH, GROUND - bottomY);

        if (hitTop || hitBottom) {
            return true;
        }
    }
    return false;
}
void drawGame(int birdY, int velocity, vector<Pipe>& pipes, int score) {
    clearScreen();

    vector<string> screen(HEIGHT, string(WIDTH, ' '));

    for (size_t i = 0; i < pipes.size(); i++) {
        Pipe p = pipes[i];
        for (int x = p.x; x < p.x + PIPE_WIDTH; x++) {
            if (x < 0 || x >= WIDTH) continue;

            for (int y = 0; y < p.gapY; y++) {
                screen[y][x] = (y == p.gapY - 1) ? '=' : '#';
            }

            int bottomY = p.gapY + GAP_HEIGHT;
            for (int y = bottomY; y < GROUND; y++) {
                screen[y][x] = (y == bottomY) ? '=' : '#';
            }
        }
    }

    for (int x = 0; x < WIDTH; x++) {
        screen[GROUND][x] = '=';
    }

    if (birdY >= 0 && birdY < HEIGHT) {
        screen[birdY][BIRD_X]     = (velocity < 0) ? '^' : 'v';
        screen[birdY][BIRD_X + 1] = '>';
    }

    cout << "=== FLAPPY BIRD ===   Score: " << score << endl;
    cout << "+" << string(WIDTH, '-') << "+" << endl;
    for (int y = 0; y < HEIGHT; y++) {
        cout << "|" << screen[y] << "|" << endl;
    }
    cout << "+" << string(WIDTH, '-') << "+" << endl;
    cout << "Controls: SPACE or W (Flap), Q (Quit)" << endl;
}

int main() {
    srand(time(0));

    int birdY = HEIGHT / 2;
    int velocity = 0;
    int score = 0;
    int spawnTimer = 0;
    bool gameOver = false;

    vector<Pipe> pipes;

    while (!gameOver) {
        
        char key = getInput();
        if (key == ' ' || key == 'w') {
            velocity = -2; 
        }
        if (key == 'q') break;

        birdY += velocity;
        if (velocity < 1) {
            velocity += 1; 
        }
        if (birdY < 0) {
            birdY = 0;     
            velocity = 0;
        }

        spawnTimer++;
        if (spawnTimer >= 18) {
            spawnTimer = 0;
            Pipe newPipe;
            newPipe.x = WIDTH - 1;
            newPipe.gapY = 2 + rand() % (GROUND - GAP_HEIGHT - 3);
            newPipe.scored = false;
            pipes.push_back(newPipe);
        }

        for (size_t i = 0; i < pipes.size(); i++) {
            pipes[i].x -= 1;
            if (!pipes[i].scored && pipes[i].x + PIPE_WIDTH < BIRD_X) {
                pipes[i].scored = true;
                score++;
            }
        }

        if (!pipes.empty() && pipes[0].x + PIPE_WIDTH < 0) {
            pipes.erase(pipes.begin());
        }

      
        if (checkCrash(birdY, pipes)) {
            gameOver = true;
        }

        drawGame(birdY, velocity, pipes, score);
        sleepMs(100);
    }

    cout << "\nCRASH! Final Score: " << score << endl;
    return 0;
}
