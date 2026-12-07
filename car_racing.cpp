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

const int WIDTH = 20;
const int HEIGHT = 20;
const int CAR_SIZE = 3;

string playerCar[3] = {
    " ^ ",
    "|#|",
    "O-O"
};

string enemyCar[3] = {
    "o-o",
    "|X|",
    " v "
};

struct Car {
    int x, y;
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

bool boxesOverlap(Car a, Car b) {
    return (a.x < b.x + CAR_SIZE && b.x < a.x + CAR_SIZE &&
            a.y < b.y + CAR_SIZE && b.y < a.y + CAR_SIZE);
}

bool checkCrash(Car player, Car enemy) {
    if (!boxesOverlap(player, enemy)) {
        return false;
    }

    for (int py = 0; py < CAR_SIZE; py++) {
        for (int px = 0; px < CAR_SIZE; px++) {
            if (playerCar[py][px] == ' ') continue;

            int worldX = player.x + px;
            int worldY = player.y + py;

            int ex = worldX - enemy.x;
            int ey = worldY - enemy.y;
            if (ex >= 0 && ex < CAR_SIZE && ey >= 0 && ey < CAR_SIZE) {
                if (enemyCar[ey][ex] != ' ') {
                    return true;
                }
            }
        }
    }
    return false;
}

void drawGame(Car player, vector<Car>& enemies, int score) {
    clearScreen();

    vector<string> road(HEIGHT, string(WIDTH, ' '));

    for (int y = 0; y < HEIGHT; y += 2) {
        road[y][WIDTH / 2] = '|';
    }

    for (size_t i = 0; i < enemies.size(); i++) {
        Car e = enemies[i];
        for (int y = 0; y < CAR_SIZE; y++) {
            for (int x = 0; x < CAR_SIZE; x++) {
                int gy = e.y + y;
                int gx = e.x + x;
                if (enemyCar[y][x] != ' ' && gy >= 0 && gy < HEIGHT && gx >= 0 && gx < WIDTH) {
                    road[gy][gx] = enemyCar[y][x];
                }
            }
        }
    }

    for (int y = 0; y < CAR_SIZE; y++) {
        for (int x = 0; x < CAR_SIZE; x++) {
            if (playerCar[y][x] != ' ') {
                road[player.y + y][player.x + x] = playerCar[y][x];
            }
        }
    }

    cout << "=== CAR RACING ===" << endl;
    cout << "Score: " << score << endl;
    for (int y = 0; y < HEIGHT; y++) {
        cout << "#" << road[y] << "#" << endl;
    }
    cout << "Controls: A (Left), D (Right), W (Up), S (Down), Q (Quit)" << endl;
}

int main() {
    srand(time(0));

    Car player;
    player.x = WIDTH / 2 - 1;
    player.y = HEIGHT - 4;

    vector<Car> enemies;
    int score = 0;
    int spawnCounter = 0;
    bool gameOver = false;

    while (!gameOver) {
        char key = getInput();
        if (key == 'a' && player.x > 0) player.x -= 2;
        if (key == 'd' && player.x < WIDTH - CAR_SIZE) player.x += 2;
        if (key == 'w' && player.y > 0) player.y -= 1;
        if (key == 's' && player.y < HEIGHT - CAR_SIZE) player.y += 1;
        if (key == 'q') break;

        spawnCounter++;
        if (spawnCounter >= 8) {
            spawnCounter = 0;
            Car newEnemy;
            newEnemy.x = rand() % (WIDTH - CAR_SIZE);
            newEnemy.y = -CAR_SIZE;

            bool canSpawn = true;
            for (size_t i = 0; i < enemies.size(); i++) {
                if (boxesOverlap(newEnemy, enemies[i])) canSpawn = false;
            }
            if (canSpawn) enemies.push_back(newEnemy);
        }

        for (size_t i = 0; i < enemies.size(); i++) {
            enemies[i].y += 1;
        }

        if (!enemies.empty() && enemies[0].y >= HEIGHT) {
            enemies.erase(enemies.begin());
            score++;
        }

        for (size_t i = 0; i < enemies.size(); i++) {
            if (checkCrash(player, enemies[i])) {
                gameOver = true;
            }
        }

        drawGame(player, enemies, score);
        sleepMs(100);
    }

    cout << "\nCRASH! Final Score: " << score << endl;
    return 0;
}
