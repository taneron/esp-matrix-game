#include <FastLED.h>

// -- Hardware Pins --
#define LED_PIN 2        // Data pin for the WS2812 matrix
#define JOYSTICK_X_PIN 0 // ADC1_CH0
#define JOYSTICK_Y_PIN 1 // ADC1_CH1
#define BUTTON_PIN 8     // Pin for the "clear path" button

// -- Matrix Configuration --
#define MATRIX_WIDTH 8
#define MATRIX_HEIGHT 8
#define NUM_LEDS (MATRIX_WIDTH * MATRIX_HEIGHT)
CRGB leds[NUM_LEDS];

// -- Game Constants --
#define MAX_DOT_PAIRS 8        // Max number of colored dot pairs per level
#define JOYSTICK_DEADZONE 1000 // Joystick sensitivity threshold
#define MOVE_DELAY 200         // Milliseconds between moves

// -- Data Structures --
struct Point
{
  uint8_t r;
  uint8_t c;
};

struct DotPair
{
  Point start;
  Point end;
  CRGB color;
};

// -- Level Data --
// Converted from your Python source. Add more levels here!
const DotPair levels[][MAX_DOT_PAIRS] = {
    // Level 0
    {{{0, 0}, {5, 5}, CRGB::Red},
     {{1, 5}, {2, 6}, CRGB::Green},
     {{1, 7}, {3, 4}, CRGB::Blue},
     {{2, 5}, {4, 4}, CRGB::Yellow},
     {{7, 1}, {3, 6}, CRGB::Purple}},
    // Level 1
    {{{0, 4}, {5, 5}, CRGB::Red},
     {{1, 5}, {2, 6}, CRGB::Green},
     {{1, 7}, {3, 4}, CRGB::Blue},
     {{2, 5}, {4, 4}, CRGB::Yellow},
     {{7, 1}, {3, 6}, CRGB::Purple}},
    // Level 2
    {{{0, 1}, {3, 0}, CRGB::Red},
     {{0, 3}, {3, 4}, CRGB::Green},
     {{1, 6}, {5, 6}, CRGB::Blue},
     {{3, 3}, {7, 3}, CRGB::Yellow},
     {{5, 0}, {7, 1}, CRGB::Cyan},
     {{7, 2}, {7, 4}, CRGB::Orange}},
    // Level 3
    {{{0, 2}, {6, 2}, CRGB::Red},
     {{1, 4}, {1, 6}, CRGB::Green},
     {{2, 3}, {4, 3}, CRGB::Blue},
     {{4, 4}, {4, 7}, CRGB::Yellow},
     {{4, 5}, {5, 4}, CRGB::Cyan},
     {{5, 7}, {7, 6}, CRGB::Orange},
     {{7, 7}, {6, 0}, CRGB::Purple}},
    // Add up to 36 levels here...
};
const int TOTAL_LEVELS = 3; // Update this as you add more levels

// -- Game State Variables --
CRGB gameGrid[MATRIX_HEIGHT][MATRIX_WIDTH];
Point currentPositions[MAX_DOT_PAIRS];
bool pathComplete[MAX_DOT_PAIRS];
int numDotPairs;
int activeDotIndex = 0;
int currentLevel = 0;

unsigned long lastMoveTime = 0;
bool blinkState = false;
unsigned long lastBlinkTime = 0;

// Helper function to map 2D coordinates to 1D LED array index
// Adjust this if your matrix has a serpentine layout
int XY(int x, int y)
{
  if (y % 2 == 1)
  { // Odd rows run right to left
    return (y * MATRIX_WIDTH) + (MATRIX_WIDTH - 1 - x);
  }
  else
  { // Even rows run left to right
    return (y * MATRIX_WIDTH) + x;
  }
}

void loadLevel(int levelNum)
{
  FastLED.clear();
  // brightness

  memset(gameGrid, 0, sizeof(gameGrid)); // Clear the grid memory

  // Find the number of dot pairs for this level
  numDotPairs = 0;
  for (int i = 0; i < MAX_DOT_PAIRS; i++)
  {
    if (levels[levelNum][i].color == CRGB::Black)
      break;
    numDotPairs++;
  }

  for (int i = 0; i < numDotPairs; i++)
  {
    const DotPair p = levels[levelNum][i];
    gameGrid[p.start.r][p.start.c] = p.color;
    gameGrid[p.end.r][p.end.c] = p.color;
    currentPositions[i] = p.start;
    pathComplete[i] = false;
  }
  activeDotIndex = 0;
}

void drawGrid()
{
  for (int r = 0; r < MATRIX_HEIGHT; r++)
  {
    for (int c = 0; c < MATRIX_WIDTH; c++)
    {
      leds[XY(c, r)] = gameGrid[r][c];
    }
  }
  FastLED.show();
}

void findNextIncompletePath()
{
  for (int i = 0; i < numDotPairs; i++)
  {
    int nextIndex = (activeDotIndex + 1 + i) % numDotPairs;
    if (!pathComplete[nextIndex])
    {
      activeDotIndex = nextIndex;
      return;
    }
  }
}

void clearCurrentPath()
{
  CRGB activeColor = levels[currentLevel][activeDotIndex].color;
  for (int r = 0; r < MATRIX_HEIGHT; r++)
  {
    for (int c = 0; c < MATRIX_WIDTH; c++)
    {
      if (gameGrid[r][c] == activeColor)
      {
        // Don't erase the start/end points
        bool isEndpoint =
            (r == levels[currentLevel][activeDotIndex].start.r &&
             c == levels[currentLevel][activeDotIndex].start.c) ||
            (r == levels[currentLevel][activeDotIndex].end.r &&
             c == levels[currentLevel][activeDotIndex].end.c);
        if (!isEndpoint)
        {
          gameGrid[r][c] = CRGB::Black;
        }
      }
    }
  }
  // Reset cursor to the start of the path
  currentPositions[activeDotIndex] = levels[currentLevel][activeDotIndex].start;
}

void levelCompleteAnimation()
{
  for (int i = 0; i < 3; i++)
  {
    FastLED.clear();
    FastLED.show();
    delay(250);
    drawGrid();
    delay(250);
  }
  delay(1000);
}

void handleInput()
{
  int xVal = analogRead(JOYSTICK_X_PIN);
  int yVal = analogRead(JOYSTICK_Y_PIN);

  int dx = 0, dy = 0;

  if (xVal < JOYSTICK_DEADZONE)
    dx = -1;
  if (xVal > (4095 - JOYSTICK_DEADZONE))
    dx = 1;
  if (yVal < JOYSTICK_DEADZONE)
    dy = -1;
  if (yVal > (4095 - JOYSTICK_DEADZONE))
    dy = 1;

  // Prioritize one direction if both are active
  if (dx != 0)
    dy = 0;

  if (dx == 0 && dy == 0)
    return; // No input

  // Check if enough time has passed since the last move
  if (millis() - lastMoveTime < MOVE_DELAY)
    return;
  lastMoveTime = millis();

  if (pathComplete[activeDotIndex])
    return; // Don't move a completed path

  Point currentPos = currentPositions[activeDotIndex];
  Point nextPos = {(uint8_t)(currentPos.r + dy), (uint8_t)(currentPos.c + dx)};

  // Boundary check
  if (nextPos.r >= MATRIX_HEIGHT || nextPos.c >= MATRIX_WIDTH)
    return;

  CRGB activeColor = levels[currentLevel][activeDotIndex].color;
  Point endPoint = levels[currentLevel][activeDotIndex].end;

  // Check if next spot is the destination
  if (nextPos.r == endPoint.r && nextPos.c == endPoint.c)
  {
    pathComplete[activeDotIndex] = true;

    // Check for game win
    bool allDone = true;
    for (int i = 0; i < numDotPairs; i++)
    {
      if (!pathComplete[i])
      {
        allDone = false;
        break;
      }
    }

    if (allDone)
    {
      levelCompleteAnimation();
      currentLevel = (currentLevel + 1) % TOTAL_LEVELS;
      loadLevel(currentLevel);
    }
    else
    {
      findNextIncompletePath();
    }
    return;
  }

  // Check if next spot is empty
  if (gameGrid[nextPos.r][nextPos.c] == CRGB::Black)
  {
    // Always restore the previous position to the active color (in case it was black due to blinking)
    gameGrid[currentPos.r][currentPos.c] = activeColor;
    // Move to the new position and set it to the active color
    gameGrid[nextPos.r][nextPos.c] = activeColor;
    currentPositions[activeDotIndex] = nextPos;
  }
}

void setup()
{
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  FastLED.addLeds<WS2812, LED_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(3); // Start low to protect your eyes and power supply

  loadLevel(currentLevel);
}

void loop()
{
  // Handle button press to clear the current path
  if (digitalRead(BUTTON_PIN) == LOW)
  {
    clearCurrentPath();
    delay(200); // Simple debounce
  }

  handleInput();

  // Blink the active cursor
  if (millis() - lastBlinkTime > 400)
  {
    lastBlinkTime = millis();
    blinkState = !blinkState;

    Point cursorPos = currentPositions[activeDotIndex];
    if (!pathComplete[activeDotIndex])
    {
      if (blinkState)
      {
        gameGrid[cursorPos.r][cursorPos.c] = CRGB::Black;
      }
      else
      {
        gameGrid[cursorPos.r][cursorPos.c] =
            levels[currentLevel][activeDotIndex].color;
      }
    }
  }

  drawGrid();
}