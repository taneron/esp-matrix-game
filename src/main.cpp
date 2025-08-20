/*
 * Complete the Paths Game for ESP32
 *
 * Guide each colored dot to its matching endpoint by drawing paths on an 8x8 LED matrix.
 * Use the joystick to move the active dot and connect all pairs without crossing paths.
 * Press the button to clear the current path if needed.
 * The current dot blinks to indicate which path is active.
 * Advance through multiple levels of increasing difficulty.
 */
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

#define BRIGHTNESS 1 // Initial brightness level (0-255)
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
  char colorCode; // Use a char code for color
};

// Color code map
struct ColorEntry
{
  char code;
  CRGB color;
};

const ColorEntry colorMap[] = {
    {'R', CRGB::Red},
    {'G', CRGB::Green},
    {'B', CRGB::Blue},
    {'Y', CRGB::Yellow},
    {'C', CRGB::Cyan},
    {'M', CRGB::Magenta},
    {'O', CRGB::Orange},
    {'P', CRGB::Purple},
    {'b', CRGB::Black},
    {'W', CRGB::White},
    {'L', CRGB::Lime},
    // Add more as needed
};

const int NUM_COLORS = sizeof(colorMap) / sizeof(ColorEntry);

CRGB getColor(char code)
{
  for (int i = 0; i < NUM_COLORS; ++i)
  {
    if (colorMap[i].code == code)
      return colorMap[i].color;
  }
  return CRGB::Black; // Default/fallback
}

void drawGrid(); // Forward declaration
void loadLevel(int levelNum);
void detectRotation(int xVal, int yVal, int xDeviation, int yDeviation,
                    int &lastDirection, int &rotationStep,
                    unsigned long &lastRotationTime, int &clockwiseCount);

// -- Level Data --
// Converted from your Python source. Add more levels here!
const DotPair levels[][MAX_DOT_PAIRS] = {
    // Level 0 - Warm-up: only one color pair
    {{{0, 0}, {5, 5}, 'R'},
     {{0, 0}, {0, 0}, 'b'},
     {{0, 0}, {0, 0}, 'b'},
     {{0, 0}, {0, 0}, 'b'},
     {{0, 0}, {0, 0}, 'b'},
     {{0, 0}, {0, 0}, 'b'},
     {{0, 0}, {0, 0}, 'b'},
     {{0, 0}, {0, 0}, 'b'}},
    // Level 1
    {{{0, 4}, {5, 5}, 'R'},
     {{1, 5}, {2, 6}, 'G'},
     {{1, 7}, {3, 4}, 'B'},
     {{2, 5}, {4, 4}, 'Y'},
     {{7, 1}, {3, 6}, 'P'},
     {{0, 0}, {0, 0}, 'b'},
     {{0, 0}, {0, 0}, 'b'},
     {{0, 0}, {0, 0}, 'b'}},
    // Level 2
    {{{0, 1}, {3, 0}, 'R'},
     {{0, 3}, {3, 4}, 'G'},
     {{1, 6}, {5, 6}, 'B'},
     {{3, 3}, {7, 3}, 'Y'},
     {{5, 0}, {7, 1}, 'C'},
     {{7, 2}, {7, 4}, 'O'},
     {{0, 0}, {0, 0}, 'b'},
     {{0, 0}, {0, 0}, 'b'}},
    // Level 3
    {{{0, 2}, {6, 2}, 'R'},
     {{1, 4}, {1, 6}, 'G'},
     {{2, 3}, {4, 3}, 'B'},
     {{4, 4}, {4, 7}, 'Y'},
     {{4, 5}, {5, 4}, 'C'},
     {{5, 7}, {7, 6}, 'O'},
     {{7, 7}, {6, 0}, 'P'},
     {{0, 0}, {0, 0}, 'b'}},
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
  // return (y * MATRIX_WIDTH) + (MATRIX_WIDTH - 1 - x);

  // if (y % 2 == 1)
  // { // Odd rows run right to left
  // }
  // else
  // { // Even rows run left to right
  return (y * MATRIX_WIDTH) + x;
  // }
}

void debugPixelSweep()
{
  // Set all pixels to black
  for (int r = 0; r < MATRIX_HEIGHT; r++)
  {
    for (int c = 0; c < MATRIX_WIDTH; c++)
    {
      gameGrid[r][c] = CRGB::Black;
    }
  }
  drawGrid();
  delay(500);

  // Sweep through all pixels, turning each one red in sequence
  for (int r = 0; r < MATRIX_HEIGHT; r++)
  {
    for (int c = 0; c < MATRIX_WIDTH; c++)
    {
      gameGrid[r][c] = CRGB::Red;
      drawGrid();
      delay(100);
    }
  }
}

void loadLevel(int levelNum)
{
  FastLED.clear();

  memset(gameGrid, 0, sizeof(gameGrid)); // Clear the grid memory

  // Find the number of dot pairs for this level
  numDotPairs = 0;
  for (int i = 0; i < MAX_DOT_PAIRS; i++)
  {
    if (getColor(levels[levelNum][i].colorCode) == CRGB::Black)
      break;
    numDotPairs++;
  }

  for (int i = 0; i < numDotPairs; i++)
  {
    const DotPair p = levels[levelNum][i];
    CRGB color = getColor(p.colorCode);
    gameGrid[p.start.r][p.start.c] = color;
    gameGrid[p.end.r][p.end.c] = color;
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
  CRGB activeColor = getColor(levels[currentLevel][activeDotIndex].colorCode);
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

void restartCurrentLevel()
{
  loadLevel(currentLevel);
  // Optionally reset any additional state here if needed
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
  static int lastDirection = -1; // 0=right,1=down,2=left,3=up
  static int rotationStep = 0;
  static unsigned long lastRotationTime = 0;
  static int clockwiseCount = 0;

  int xVal = analogRead(JOYSTICK_X_PIN);
  int yVal = analogRead(JOYSTICK_Y_PIN);
  Serial.print("Joystick X: ");
  Serial.print(xVal);
  Serial.print("  Y: ");
  Serial.println(yVal);

  int dx = 0, dy = 0;

  // Determine axis movement, prioritizing the axis with the largest deviation from center
  int xDeviation = 0, yDeviation = 0;
  if (xVal < JOYSTICK_DEADZONE)
    xDeviation = abs(xVal - 0);
  else if (xVal > (4095 - JOYSTICK_DEADZONE))
    xDeviation = abs(xVal - 4095);

  if (yVal < JOYSTICK_DEADZONE)
    yDeviation = abs(yVal - 0);
  else if (yVal > (4095 - JOYSTICK_DEADZONE))
    yDeviation = abs(yVal - 4095);

  Serial.print("xDeviation: ");
  Serial.print(xDeviation);
  Serial.print("  yDeviation: ");
  Serial.println(yDeviation);

  detectRotation(xVal, yVal, xDeviation, yDeviation,
                 lastDirection, rotationStep,
                 lastRotationTime, clockwiseCount);

  // The rest of the function is unchanged (original movement logic)
  if (xDeviation > yDeviation && xDeviation > 0)
  {
    // Invert X axis: left = +1, right = -1
    dx = (xVal < JOYSTICK_DEADZONE) ? -1 : 1;
    dy = 0;
    Serial.println("Moving on X axis");
  }
  else if (yDeviation > 0)
  {
    dy = (yVal < JOYSTICK_DEADZONE) ? 1 : -1;
    dx = 0;
    Serial.println("Moving on Y axis");
  }

  Serial.print("dx: ");
  Serial.print(dx);
  Serial.print("  dy: ");
  Serial.println(dy);

  if (dx == 0 && dy == 0)
  {
    Serial.println("No input detected, returning.");
    return; // No input
  }

  // Check if enough time has passed since the last move
  if (millis() - lastMoveTime < MOVE_DELAY)
  {
    Serial.println("Move delay not elapsed, returning.");
    return;
  }
  lastMoveTime = millis();

  if (pathComplete[activeDotIndex])
  {
    Serial.println("Path already complete, returning.");
    return; // Don't move a completed path
  }

  Point currentPos = currentPositions[activeDotIndex];
  Point nextPos = {(uint8_t)(currentPos.r + dy), (uint8_t)(currentPos.c + dx)};
  Serial.print("CurrentPos: (");
  Serial.print(currentPos.r);
  Serial.print(", ");
  Serial.print(currentPos.c);
  Serial.print(")  NextPos: (");
  Serial.print(nextPos.r);
  Serial.print(", ");
  Serial.print(nextPos.c);
  Serial.println(")");

  // Boundary check
  if (nextPos.r >= MATRIX_HEIGHT || nextPos.c >= MATRIX_WIDTH)
  {
    Serial.println("Next position out of bounds, returning.");
    return;
  }

  CRGB activeColor = getColor(levels[currentLevel][activeDotIndex].colorCode);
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

void detectRotation(int xVal, int yVal, int xDeviation, int yDeviation,
                    int &lastDirection, int &rotationStep,
                    unsigned long &lastRotationTime, int &clockwiseCount)
{
  // Detect joystick direction (right, down, left, up)
  int direction = -1;
  if (xDeviation > yDeviation && xDeviation > 0)
  {
    direction = (xVal < JOYSTICK_DEADZONE) ? 2 : 0; // left : right
  }
  else if (yDeviation > 0)
  {
    direction = (yVal < JOYSTICK_DEADZONE) ? 1 : 3; // down : up
  }

  // Clockwise order: right(0) -> down(1) -> left(2) -> up(3) -> right(0) ...
  if (direction != -1 && direction != lastDirection)
  {
    unsigned long now = millis();
    if (now - lastRotationTime > 1500)
    {
      // Too slow, reset
      rotationStep = 0;
      clockwiseCount = 0;
    }
    lastRotationTime = now;

    if ((lastDirection == -1 && direction == 0) ||
        (lastDirection != -1 && direction == (lastDirection + 1) % 4))
    {
      rotationStep++;
      if (rotationStep == 4)
      {
        clockwiseCount++;
        Serial.print("Clockwise rotation detected! Count: ");
        Serial.println(clockwiseCount);
        rotationStep = 0;
        if (clockwiseCount == 1)
        {
          clearCurrentPath();
        }
        else if (clockwiseCount == 2)
        {
          restartCurrentLevel();
          clockwiseCount = 0; // Reset after restart
        }
      }
    }
    else
    {
      // Not a valid next step, reset
      rotationStep = (direction == 0) ? 1 : 0;
      clockwiseCount = 0;
    }
    lastDirection = direction;
  }
}

void setup()
{
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  FastLED.addLeds<WS2812, LED_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(BRIGHTNESS); // Start low to protect your eyes and power supply

  debugPixelSweep(); // Debug routine: sweep red pixel across all positions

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
            getColor(levels[currentLevel][activeDotIndex].colorCode);
      }
    }
  }

  drawGrid();
}