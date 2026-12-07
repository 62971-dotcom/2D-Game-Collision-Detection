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
const int HEIGHT = 15;

struct Point {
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

bool hitsWall(Point p) {
    return (p.x < 0 || p.x >= WIDTH || p.y < 0 || p.y >= HEIGHT);
}

bool hitsBody(Point p, vector<Point>& snake, bool ignoreTail) {
    size_t limit = snake.size();
    if (ignoreTail && limit > 0) {
        limit--;
    }

    for (size_t i = 0; i < limit; i++) {
        if (snake[i].x == p.x && snake[i].y == p.y) {
            return true;
        }
    }
    return false;
}

Point spawnFood(vector<Point>& snake) {
    Point food;
    while (true) {
        food.x = rand() % WIDTH;
        food.y = rand() % HEIGHT;
        if (!hitsBody(food, snake, false)) {
            return food;
        }
    }
}

void drawGame(vector<Point>& snake, Point food, int score) {
    clearScreen();

    vector<string> grid(HEIGHT, string(WIDTH, ' '));

    grid[food.y][food.x] = '*';

    for (size_t i = 1; i < snake.size(); i++) {
        grid[snake[i].y][snake[i].x] = 'o';
    }

    grid[snake[0].y][snake[0].x] = '@';

    cout << "=== SNAKE ===   Score: " << score << endl;
    cout << "+" << string(WIDTH, '-') << "+" << endl;
    for (int y = 0; y < HEIGHT; y++) {
        cout << "|" << grid[y] << "|" << endl;
    }
    cout << "+" << string(WIDTH, '-') << "+" << endl;
    cout << "Controls: W (Up), S (Down), A (Left), D (Right), Q (Quit)" << endl;
}

int main() {
    srand(time(0));

    vector<Point> snake;
    Point p1 = {WIDTH / 2, HEIGHT / 2};
    Point p2 = {WIDTH / 2 - 1, HEIGHT / 2};
    Point p3 = {WIDTH / 2 - 2, HEIGHT / 2};
    snake.push_back(p1);
    snake.push_back(p2);
    snake.push_back(p3);

    int dirX = 1;
    int dirY = 0;
    Point food = spawnFood(snake);
    int score = 0;
    bool gameOver = false;

    while (!gameOver) {
        char key = getInput();
        if (key == 'w' && dirY != 1)  { dirX = 0;  dirY = -1; }
        if (key == 's' && dirY != -1) { dirX = 0;  dirY = 1;  }
        if (key == 'a' && dirX != 1)  { dirX = -1; dirY = 0;  }
        if (key == 'd' && dirX != -1) { dirX = 1;  dirY = 0;  }
        if (key == 'q') break;

        Point nextHead;
        nextHead.x = snake[0].x + dirX;
        nextHead.y = snake[0].y + dirY;

      
        bool ateFood = (nextHead.x == food.x && nextHead.y == food.y);

        if (hitsWall(nextHead) || hitsBody(nextHead, snake, !ateFood)) {
            gameOver = true;
        } else {
            snake.insert(snake.begin(), nextHead);

            if (ateFood) {
                score += 10;
                food = spawnFood(snake);
            } else {
                snake.pop_back();
            }
        }

        drawGame(snake, food, score);
        sleepMs(120);
    }

    cout << "\nGAME OVER! Final Score: " << score << endl;
    return 0;
}
