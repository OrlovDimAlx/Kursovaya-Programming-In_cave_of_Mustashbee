#include <FL/Fl.H>
#include <FL/Fl_Window.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Box.H>
#include <FL/fl_draw.H>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <cmath>

// Константы поля
const int FIELD_WIDTH = 5;
const int FIELD_HEIGHT = 5;
const int EXIT_X = 2;
const int EXIT_Y = 4;
const int NUM_HOLES = 5;
const int NUM_GENERATORS = 3;
const int NUM_TREASURE = 1;

// Цвета
Fl_Color COLOR_UNKNOWN = fl_rgb_color(0, 0, 0);
Fl_Color COLOR_NOTHING = fl_rgb_color(193, 205, 205);
Fl_Color COLOR_EXIT = fl_rgb_color(248, 248, 255);
Fl_Color COLOR_HOLE = fl_rgb_color(139, 69, 19);
Fl_Color COLOR_GENERATOR = fl_rgb_color(30, 144, 255);
Fl_Color COLOR_ACTIVATED_GENERATOR = fl_rgb_color(255, 0, 255);
Fl_Color COLOR_TREASURE = fl_rgb_color(255, 215, 0);
Fl_Color COLOR_PICKED_UP_TREASURE = fl_rgb_color(193, 205, 205);
Fl_Color COLOR_PLAYER = fl_rgb_color(127, 255, 0);
Fl_Color COLOR_MONSTER = fl_rgb_color(205, 0, 0);

enum class CellType {
    Nothing, Exit, Hole, Generator, ActivatedGenerator, Treasure, PickedUpTreasure
};

enum class GameState {
    Menu, Playing, Paused, DefeatHole, DefeatMonster, Win
};

struct Cell {
    CellType type = CellType::Nothing;
    bool usable = false;
    bool visible = false;
    bool opening = false;
    bool used = false;
};

class Field;
class Player;
class Monster;
class GameBoard;
class MainWindow;

class Field {
public:
    Field() {
        cells.resize(FIELD_WIDTH, std::vector<Cell>(FIELD_HEIGHT));
        setCell(EXIT_X, EXIT_Y, CellType::Exit);
        cells[EXIT_X][EXIT_Y].visible = true;
        cells[EXIT_X][EXIT_Y].usable = true;
        generateObjects(NUM_HOLES, CellType::Hole);
        generateObjects(NUM_GENERATORS, CellType::Generator, CellType::Hole);
        generateObjects(NUM_TREASURE, CellType::Treasure);
        quantityActivated = 0;
        nearlyActivated = false;
        treasurePickedUp = false;
    }

    Cell& getCell(int x, int y) { return cells[x][y]; }
    void setCell(int x, int y, CellType t) {
        cells[x][y].type = t;
        cells[x][y].usable = (t == CellType::Exit || t == CellType::Generator || t == CellType::Treasure);
    }

    int getWidth()  const { return FIELD_WIDTH; }
    int getHeight() const { return FIELD_HEIGHT; }

    bool isTreasurePickedUp() const { return treasurePickedUp; }
    int  getActivatedCount() const { return quantityActivated; }
    bool isNearlyActivated() const { return nearlyActivated; }
    void resetNearlyActivated()    { nearlyActivated = false; }

    void openExit() { cells[EXIT_X][EXIT_Y].opening = true; }

    bool useObject(int x, int y, bool& treasurePicked, bool& exitUsed) {
        Cell& cell = cells[x][y];
        if (cell.type == CellType::Generator) {
            cell.type = CellType::ActivatedGenerator;
            quantityActivated++;
            nearlyActivated = true;
            return true;
        }
        else if (cell.type == CellType::Treasure) {
            if (quantityActivated == NUM_GENERATORS) {
                cell.type = CellType::PickedUpTreasure;
                treasurePickedUp = true;
                openExit();
                treasurePicked = true;
            }
        }
        else if (cell.type == CellType::Exit && cell.opening) {
            cell.used = true;
            exitUsed = true;
        }
        return false;
    }

    int countNeighbors(int x, int y, CellType unwanted) {
        int cnt = 0;
        const int dx[] = {0, 1, 0, -1};
        const int dy[] = {1, 0, -1, 0};
        for (int i = 0; i < 4; ++i) {
            int nx = x + dx[i];
            int ny = y + dy[i];
            if (nx < 0 || nx >= FIELD_WIDTH || ny < 0 || ny >= FIELD_HEIGHT)
                cnt++;
            else if (cells[nx][ny].type == unwanted)
                cnt++;
        }
        return cnt;
    }

    void generateObjects(int quantity, CellType type, CellType unwanted = CellType::Nothing) {
        int count = 0;
        while (count < quantity) {
            int x = rand() % FIELD_WIDTH;
            int y = rand() % FIELD_HEIGHT;
            if (cells[x][y].type == CellType::Nothing) {
                if (unwanted == CellType::Nothing || countNeighbors(x, y, unwanted) != 4) {
                    setCell(x, y, type);
                    count++;
                }
            }
        }
    }

private:
    std::vector<std::vector<Cell>> cells;
    int quantityActivated;
    bool nearlyActivated;
    bool treasurePickedUp;
};

class Player {
public:
    Player(Field* f) : field(f), x(EXIT_X), y(EXIT_Y) {}

    void moveUp()    { if (y - 1 >= 0) { y--; visit(); } }
    void moveDown()  { if (y + 1 < FIELD_HEIGHT) { y++; visit(); } }
    void moveLeft()  { if (x - 1 >= 0) { x--; visit(); } }
    void moveRight() { if (x + 1 < FIELD_WIDTH)  { x++; visit(); } }

    void makeNeighborsVisible() {
        if (x+1 < FIELD_WIDTH)  field->getCell(x+1, y).visible = true;
        if (x-1 >= 0)           field->getCell(x-1, y).visible = true;
        if (y+1 < FIELD_HEIGHT) field->getCell(x, y+1).visible = true;
        if (y-1 >= 0)           field->getCell(x, y-1).visible = true;
    }

    int getX() const { return x; }
    int getY() const { return y; }

private:
    void visit() { field->getCell(x, y).visible = true; }
    Field* field;
    int x, y;
};

class Monster {
public:
    Monster(Field* f, int playerX, int playerY) : field(f) {
        do {
            x = rand() % FIELD_WIDTH;
            y = rand() % FIELD_HEIGHT;
        } while (abs(x - playerX) <= 1 && abs(y - playerY) <= 1);
        attacking = false;
        lastDir = -1;
    }

    void move() {
        if (attacking) {
            attackStep();
            return;
        }
        const int dx[] = {0, 0, -1, 1}; // up, down, left, right
        const int dy[] = {-1, 1, 0, 0};
        int opposite[] = {1, 0, 3, 2};
        for (int attempt = 0; attempt < 10; ++attempt) {
            int d = rand() % 4;
            if (lastDir != -1 && d == opposite[lastDir]) continue;
            int nx = x + dx[d], ny = y + dy[d];
            if (nx >= 0 && nx < FIELD_WIDTH && ny >= 0 && ny < FIELD_HEIGHT) {
                x = nx; y = ny;
                lastDir = d;
                break;
            }
        }
    }

    void startAttack(int tx, int ty) {
        attacking = true;
        targetX = tx;
        targetY = ty;
    }

    bool isAttacking() const { return attacking; }
    int getX() const { return x; }
    int getY() const { return y; }

private:
    void attackStep() {
        int dx = targetX - x;
        int dy = targetY - y;
        bool moved = false;
        for (int attempt = 0; attempt < 10 && !moved; ++attempt) {
            if (rand() % 2 == 0) {
                if (dx > 0)      { x++; moved = true; }
                else if (dx < 0) { x--; moved = true; }
            } else {
                if (dy > 0)      { y++; moved = true; }
                else if (dy < 0) { y--; moved = true; }
            }
        }
        if (x == targetX && y == targetY) attacking = false;
    }

    Field* field;
    int x, y;
    bool attacking;
    int targetX, targetY;
    int lastDir;
};

class GameBoard : public Fl_Widget {
public:
    GameBoard(int X, int Y, int W, int H, Field* f, Player* p, Monster* m)
        : Fl_Widget(X, Y, W, H), field(f), player(p), monster(m) {
        cellSize = W / FIELD_WIDTH;
        showMonster = false;
    }

    void setShowMonster(bool v) { showMonster = v; redraw(); }

protected:
    void draw() override {
        for (int i = 0; i < FIELD_WIDTH; ++i) {
            for (int j = 0; j < FIELD_HEIGHT; ++j) {
                int cx = x() + i * cellSize;
                int cy = y() + j * cellSize;
                Cell& cell = field->getCell(i, j);
                Fl_Color bg = COLOR_UNKNOWN;
                if (cell.visible) {
                    switch (cell.type) {
                        case CellType::Nothing:           bg = COLOR_NOTHING; break;
                        case CellType::Exit:              bg = COLOR_EXIT; break;
                        case CellType::Hole:              bg = COLOR_HOLE; break;
                        case CellType::Generator:         bg = COLOR_GENERATOR; break;
                        case CellType::ActivatedGenerator:bg = COLOR_ACTIVATED_GENERATOR; break;
                        case CellType::Treasure:          bg = COLOR_TREASURE; break;
                        case CellType::PickedUpTreasure:  bg = COLOR_PICKED_UP_TREASURE; break;
                    }
                }
                fl_draw_box(FL_FLAT_BOX, cx, cy, cellSize, cellSize, bg);
                fl_color(FL_BLACK);
                fl_rect(cx, cy, cellSize, cellSize);
            }
        }
        int ps = cellSize / 2;
        int px = x() + player->getX() * cellSize + (cellSize - ps) / 2;
        int py = y() + player->getY() * cellSize + (cellSize - ps) / 2;
        fl_draw_box(FL_FLAT_BOX, px, py, ps, ps, COLOR_PLAYER);
        if (showMonster) {
            int mx = x() + monster->getX() * cellSize + (cellSize - ps) / 2;
            int my = y() + monster->getY() * cellSize + (cellSize - ps) / 2;
            fl_draw_box(FL_FLAT_BOX, mx, my, ps, ps, COLOR_MONSTER);
        }
    }

private:
    Field* field;
    Player* player;
    Monster* monster;
    int cellSize;
    bool showMonster;
};

class MainWindow : public Fl_Window {
public:
    MainWindow(int w, int h, const char* title) : Fl_Window(w, h, title) {
        srand(time(nullptr));
        state = GameState::Menu;
        field = nullptr; player = nullptr; monster = nullptr; gameBoard = nullptr;

        // Главное меню (дочернее к this)
        mainMenu = new Fl_Group(0, 0, w, h);
        Fl_Button* startBtn = new Fl_Button(w/2-50, h/2-40, 100, 30, "Начать игру");
        startBtn->callback(startGameCB, this);
        Fl_Button* quitBtn = new Fl_Button(w/2-50, h/2+10, 100, 30, "Выйти");
        quitBtn->callback(quitCB, this);
        mainMenu->end();

        // Игровая группа
        gameGroup = new Fl_Group(0, 0, w, h);
        gameGroup->hide();
        gameGroup->end();

        // Меню паузы
        pauseGroup = new Fl_Group(0, 0, w, h);
        Fl_Box* pauseMsg = new Fl_Box(w/2-80, h/2-60, 160, 30, "Вы хотите покинуть игру?");
        Fl_Button* pauseYes = new Fl_Button(w/2-80, h/2-20, 70, 30, "Да");
        pauseYes->callback(pauseYesCB, this);
        Fl_Button* pauseNo = new Fl_Button(w/2+10, h/2-20, 70, 30, "Нет");
        pauseNo->callback(pauseNoCB, this);
        pauseGroup->end();
        pauseGroup->hide();

        // Сообщение (поражение/победа)
        messageGroup = new Fl_Group(0, 0, w, h);
        messageBox = new Fl_Box(w/2-120, h/2-60, 240, 30, "");
        Fl_Button* msgNext = new Fl_Button(w/2-40, h/2-20, 80, 30, "Далее");
        msgNext->callback(messageNextCB, this);
        messageGroup->end();
        messageGroup->hide();

        // Добавляем все группы к окну
        add(mainMenu);
        add(gameGroup);
        add(pauseGroup);
        add(messageGroup);

        end();
        resizable(this);
        show();
    }

    ~MainWindow() { resetGame(); }

private:
    // Вспомогательный метод: показать только одну группу, скрыв остальные
    void showGroup(Fl_Group* group) {
        mainMenu->hide();
        gameGroup->hide();
        pauseGroup->hide();
        messageGroup->hide();
        group->show();
        redraw();
    }

    void startGame() {
        resetGame();
        field = new Field();
        player = new Player(field);
        monster = new Monster(field, player->getX(), player->getY());
        int bs = 250;
        gameBoard = new GameBoard(w()/2 - bs/2, h()/2 - bs/2, bs, bs, field, player, monster);
        gameGroup->add(gameBoard);
        showGroup(gameGroup);
        state = GameState::Playing;
    }

    void showMainMenu() {
        resetGame();
        showGroup(mainMenu);
        state = GameState::Menu;
    }

    void pauseGame() {
        showGroup(pauseGroup);
        state = GameState::Paused;
    }

    void resumeGame() {
        showGroup(gameGroup);
        state = GameState::Playing;
    }

    void defeatHole() {
        state = GameState::DefeatHole;
        messageBox->label("Вы упали в яму");
        showGroup(messageGroup);
    }

    void defeatMonster() {
        state = GameState::DefeatMonster;
        messageBox->label("Вы съедены");
        showGroup(messageGroup);
    }

    void winGame() {
        state = GameState::Win;
        messageBox->label("Вы победили");
        showGroup(messageGroup);
    }

    void resetGame() {
        if (gameBoard) {
            gameGroup->remove(gameBoard);
            delete gameBoard;
            gameBoard = nullptr;
        }
        delete field; field = nullptr;
        delete player; player = nullptr;
        delete monster; monster = nullptr;
    }

    bool isDefeatByMonster() {
        int dx = abs(player->getX() - monster->getX());
        int dy = abs(player->getY() - monster->getY());
        return (dx == 0 && dy == 1) || (dx == 1 && dy == 0) || (dx == 0 && dy == 0);
    }

    void showMonsterTemporarily() {
        gameBoard->setShowMonster(true);
        Fl::remove_timeout(monsterTimeoutCB, this);
        Fl::add_timeout(1.0, monsterTimeoutCB, this);
    }

    static void monsterTimeoutCB(void* v) {
        MainWindow* mw = (MainWindow*)v;
        if (mw->gameBoard) mw->gameBoard->setShowMonster(false);
    }

    void gameMove(int action) {
    if (state != GameState::Playing) return;

    switch (action) {
        case 0: player->moveUp(); break;     // w
        case 1: player->moveDown(); break;   // s
        case 2: player->moveLeft(); break;   // a
        case 3: player->moveRight(); break;  // d
        case 4: { // Использовать объект
            bool treasurePicked = false, exitUsed = false;
            bool genActivated = field->useObject(player->getX(), player->getY(), treasurePicked, exitUsed);
            if (genActivated) {
                monster->startAttack(player->getX(), player->getY());
            }
            if (exitUsed) { winGame(); return; }
            break;
        }
        case 5: player->makeNeighborsVisible(); break;
        case 6: showMonsterTemporarily(); break; // убрали return
    }

    // Проверка ямы и монстра
    if (field->getCell(player->getX(), player->getY()).type == CellType::Hole) {
        defeatHole(); return;
    }
    if (isDefeatByMonster()) {
        defeatMonster(); return;
    }

    // Ход монстра 
    monster->move();
    gameBoard->redraw();
}

    int handle(int event) override {
    if (state == GameState::Playing) {
        if (event == FL_KEYUP) {
            int key = Fl::event_key();
            switch (key) {
                case 'w': gameMove(0); return 1; // w -> вверх (moveUp)
                case 's': gameMove(1); return 1; // s -> вниз (moveDown)
                case 'a': gameMove(2); return 1; // a -> влево (moveLeft)
                case 'd': gameMove(3); return 1; // d -> вправо (moveRight)
                case 'u': gameMove(4); return 1; // использовать объект
                case 'l': gameMove(5); return 1; // осветить соседей
                case 'i': gameMove(6); return 1; // показать монстра
                case 'q': pauseGame(); return 1; // меню паузы
            }
        }
    } else if (state == GameState::Paused) {
        if (event == FL_KEYUP && Fl::event_key() == 'q') {
            resumeGame(); return 1;
        }
    }
    return Fl_Window::handle(event);
    }

    static void startGameCB(Fl_Widget*, void* v)   { ((MainWindow*)v)->startGame(); }
    static void quitCB(Fl_Widget*, void* v)        { ((MainWindow*)v)->hide(); }
    static void pauseYesCB(Fl_Widget*, void* v)    { ((MainWindow*)v)->showMainMenu(); }
    static void pauseNoCB(Fl_Widget*, void* v)     { ((MainWindow*)v)->resumeGame(); }
    static void messageNextCB(Fl_Widget*, void* v) { ((MainWindow*)v)->showMainMenu(); }

    GameState state;
    Field* field;
    Player* player;
    Monster* monster;
    GameBoard* gameBoard;

    Fl_Group *mainMenu, *gameGroup, *pauseGroup, *messageGroup;
    Fl_Box* messageBox;
};

int main() {
    MainWindow win(400, 400, "В пещере Мусташби");
    return Fl::run();
}