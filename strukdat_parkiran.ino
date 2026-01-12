#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <string.h>

// ================= STRUCT =================
struct Car {
  char plate[10];
  int slot;
};

struct Node {
  Car car;
  Node* next;
};

struct BST {
  Car car;
  BST* left;
  BST* right;
};

struct HashNode {
  Car car;
  HashNode* next;
};

// ================= LCD =================
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ================= KONSTANTA =================
#define MAX_SLOTS 5
#define MAX_QUEUE 5
#define MAX_STACK 5
#define MAX_GRAPH 4
#define HASH_SIZE 10

#define LED_KOSONG 2
#define LED_ADA 3
#define LED_FULL 4
#define BTN_ENTER 5
#define BTN_EXIT 6

// ================= KEYPAD =================
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {7, 8, 9, 10};
byte colPins[COLS] = {11, 12, 13, A0};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// ================= VARIABEL =================
Car queueArr[MAX_QUEUE];
int qFront = 0, qRear = 0, qCount = 0;
bool queueFull = false;

Car stackArr[MAX_STACK];
int top = -1;

Node* head = NULL;
int usedSlots = 0;

HashNode* hashTable[HASH_SIZE] = { NULL };

int graph[MAX_GRAPH][MAX_GRAPH] = {
  {0,1,0,0},
  {1,0,1,0},
  {0,1,0,1},
  {0,0,1,0}
};

char inputPlate[10];
int plateIdx = 0;

// ================= PROTOTIPE =================
bool QUEUE(Car c);
bool DEQUEUE(Car &c);
void PUSH(Car c);
void addCar(Car c);
bool removeCar(char* plate, Car &out);

int hashPlate(char* plate);
void hashInsert(Car c);
bool hashFind(char* plate, Car &out);
void hashRemove(char* plate);

BST* bstInsert(BST* root, Car c);
void bstInorder(BST* root);
void bstFree(BST* root);

void handleEnter(char* plate);
void handleExit(char* plate);
void handleSerialInput();

void updateLCD();
void updateIndikator();
void showHistory();
void showSortedCars();
void showGraph();

// ================= SETUP =================
void setup() {
  Serial.begin(9600);

  pinMode(LED_KOSONG, OUTPUT);
  pinMode(LED_ADA, OUTPUT);
  pinMode(LED_FULL, OUTPUT);
  pinMode(BTN_ENTER, INPUT_PULLUP);
  pinMode(BTN_EXIT, INPUT_PULLUP);

  lcd.init();
  lcd.backlight();

  updateLCD();
}

// ================= LOOP =================
void loop() {
  if (Serial.available()) handleSerialInput();

  char key = keypad.getKey();
  if (key) {
    if (key == '*') {
      plateIdx = 0;
      memset(inputPlate, 0, sizeof(inputPlate));
    }
    else if (plateIdx < 9) {
      inputPlate[plateIdx++] = key;
      inputPlate[plateIdx] = '\0';
    }
    updateLCD();
  }

  if (digitalRead(BTN_ENTER) == LOW) {
    if (plateIdx > 0) handleEnter(inputPlate);
    plateIdx = 0;
    memset(inputPlate, 0, sizeof(inputPlate)); // HAPUS INPUT
    updateLCD();
    delay(300);
  }

  if (digitalRead(BTN_EXIT) == LOW) {
    if (plateIdx > 0) handleExit(inputPlate);
    plateIdx = 0;
    memset(inputPlate, 0, sizeof(inputPlate)); // HAPUS INPUT
    updateLCD();
    delay(300);
  }
}

// ================= LCD =================
void updateLCD() {
  lcd.clear();
  lcd.setCursor(0,0);

  if (usedSlots == MAX_SLOTS && queueFull) {
    lcd.print("ANTRIAN PENUH");
  }
  else if (usedSlots == MAX_SLOTS) {
    lcd.print("PARKIRAN PENUH");
  }
  else {
    lcd.print("Sisa Parkir: ");
    lcd.print(MAX_SLOTS - usedSlots);
  }

  lcd.setCursor(0,1);
  lcd.print("Plat: ");
  lcd.print(inputPlate);

  updateIndikator();
}

void updateIndikator() {
  digitalWrite(LED_KOSONG, usedSlots == 0);
  digitalWrite(LED_ADA, usedSlots > 0 && usedSlots < MAX_SLOTS);
  digitalWrite(LED_FULL, usedSlots == MAX_SLOTS);
}

// ================= MASUK =================
void handleEnter(char* plate) {
  Car tmp;
  if (hashFind(plate, tmp)) return;

  Car c;
  strcpy(c.plate, plate);

  if (usedSlots < MAX_SLOTS) {
    c.slot = usedSlots + 1;
    addCar(c);
    hashInsert(c);
  }
  else {
    QUEUE(c);
  }
}

// ================= KELUAR =================
void handleExit(char* plate) {
  Car c;
  if (!hashFind(plate, c)) return;

  if (removeCar(plate, c)) {
    hashRemove(plate);
    PUSH(c);

    Car next;
    if (DEQUEUE(next)) {
      next.slot = usedSlots + 1;
      addCar(next);
      hashInsert(next);
    }
  }
}

// ================= QUEUE =================
bool QUEUE(Car c) {
  if (qCount == MAX_QUEUE) {
    queueFull = true;
    return false;
  }
  queueArr[qRear] = c;
  qRear = (qRear + 1) % MAX_QUEUE;
  qCount++;
  queueFull = false;
  return true;
}

bool DEQUEUE(Car &c) {
  if (qCount == 0) return false;
  c = queueArr[qFront];
  qFront = (qFront + 1) % MAX_QUEUE;
  qCount--;
  queueFull = false;
  return true;
}

// ================= STACK =================
void PUSH(Car c) {
  if (top < MAX_STACK - 1)
    stackArr[++top] = c;
}

// ================= LINKED LIST =================
void addCar(Car c) {
  Node* n = new Node;
  n->car = c;
  n->next = head;
  head = n;
  usedSlots++;
}

bool removeCar(char* plate, Car &out) {
  Node *cur = head, *prev = NULL;
  while (cur) {
    if (strcmp(cur->car.plate, plate) == 0) {
      out = cur->car;
      if (prev) prev->next = cur->next;
      else head = cur->next;
      delete cur;
      usedSlots--;
      return true;
    }
    prev = cur;
    cur = cur->next;
  }
  return false;
}

// ================= HASH =================
int hashPlate(char* plate) {
  int h = 0;
  for (int i=0; plate[i]; i++)
    h = (h*31 + plate[i]) % HASH_SIZE;
  return h;
}

void hashInsert(Car c) {
  int idx = hashPlate(c.plate);
  HashNode* n = new HashNode{c, hashTable[idx]};
  hashTable[idx] = n;
}

bool hashFind(char* plate, Car &out) {
  int idx = hashPlate(plate);
  HashNode* cur = hashTable[idx];
  while (cur) {
    if (!strcmp(cur->car.plate, plate)) {
      out = cur->car;
      return true;
    }
    cur = cur->next;
  }
  return false;
}

void hashRemove(char* plate) {
  int idx = hashPlate(plate);
  HashNode *cur = hashTable[idx], *prev = NULL;
  while (cur) {
    if (!strcmp(cur->car.plate, plate)) {
      if (prev) prev->next = cur->next;
      else hashTable[idx] = cur->next;
      delete cur;
      return;
    }
    prev = cur;
    cur = cur->next;
  }
}

// ================= BST =================
BST* bstInsert(BST* root, Car c) {
  if (!root) return new BST{c,NULL,NULL};
  if (strcmp(c.plate, root->car.plate) < 0)
    root->left = bstInsert(root->left, c);
  else
    root->right = bstInsert(root->right, c);
  return root;
}

void bstInorder(BST* root) {
  if (!root) return;
  bstInorder(root->left);
  Serial.println(root->car.plate);
  bstInorder(root->right);
}

void bstFree(BST* root) {
  if (!root) return;
  bstFree(root->left);
  bstFree(root->right);
  delete root;
}

void showSortedCars() {
  BST* root = NULL;
  Node* t = head;
  while (t) {
    root = bstInsert(root, t->car);
    t = t->next;
  }
  bstInorder(root);
  bstFree(root);
}

// ================= SERIAL =================
void handleSerialInput() {
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  if (cmd.startsWith("IN ")) handleEnter((char*)cmd.substring(3).c_str());
  else if (cmd.startsWith("OUT ")) handleExit((char*)cmd.substring(4).c_str());
  else if (cmd == "SORT") showSortedCars();
  else if (cmd == "MAP") showGraph();
  else if (cmd == "HISTORY") showHistory();
}

// ================= OUTPUT =================
void showHistory() {
  Serial.println("HISTORY:");
  for (int i = top; i >= 0; i--)
    Serial.println(stackArr[i].plate);
}

void showGraph() {
  for (int i=0;i<MAX_GRAPH;i++) {
    for (int j=0;j<MAX_GRAPH;j++) {
      Serial.print(graph[i][j]);
      Serial.print(" ");
    }
    Serial.println();
  }
}
