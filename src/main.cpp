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

// -- Control Configuration --
bool mirror_x = true; // Mirror screen X-axis (joystick L/R)
bool mirror_y = false; // Mirror screen Y-axis (joystick U/D)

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
    {'-', CRGB::Black},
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
void showLevelNumber(int level);
void drawDigit(int digit, int c, int r, CRGB color);

/*
 * -- Level Data --
 * Now using string array notation with '-' for empty spaces.
 */

// Level 1 (index 0)
const char *level_01[8] = {
    "----R---",
    "---P-GB-",
    "----BG--",
    "---Y-R--",
    "----B---",
    "-----R--",
    "--------",
    "-Y------"};

const char *level_02[8] = {
    "-R-G----",
    "------B-",
    "--------",
    "R-YGB---",
    "--------",
    "P---C-B-",
    "--------",
    "-P-YC---"};

const char *level_03[8] = {
    "--R-----",
    "----G-G-",
    "---B----",
    "--------",
    "----YP--",
    "----C-Y-",
    "--R-----",
    "-------P"};

const char *level_04[8] = {
    "R-------",
    "-------G",
    "----B---",
    "--Y---P-",
    "-----R-C",
    "--P-Y---",
    "--B---G-",
    "--------"};

const char *level_05[8] = {
    "-------R",
    "----G---",
    "--------",
    "--B-Y-Y-",
    "--P---C-",
    "--------",
    "--R-----",
    "--G-B-P-"};

const char *level_06[8] = {
    "R------B",
    "G---Y---",
    "P-------",
    "--------",
    "--------",
    "-----C-O",
    "--B-G---",
    "--P-R-Y-"};

const char *level_07[8] = {
    "-------R",
    "G----B--",
    "---Y-C--",
    "--P---O-",
    "--B-Y---",
    "--------",
    "--R-----",
    "--------"};

const char *level_08[8] = {
    "------RG",
    "--------",
    "--B-----",
    "--------",
    "-----Y--",
    "--P-C-O-",
    "--G-B-Y-",
    "------P-"};

const char *level_09[8] = {
    "--------",
    "--R-G---",
    "--B-----",
    "G---Y---",
    "P-C-O---",
    "R-B-----",
    "------Y-",
    "--------"};

const char *level_10[8] = {
    "----R-RB",
    "--Y---G-",
    "--------",
    "--P-----",
    "--B-C-Y-",
    "--------",
    "------G-",
    "P-------"};

const char *level_11[8] = {
    "------RG",
    "------B-",
    "-----Y--",
    "----P-B-",
    "--R-C---",
    "----O-C-",
    "------Y-",
    "G-P-O---"};

const char *level_12[8] = {
    "--R---G-",
    "-----B--",
    "------Y-",
    "--P-----",
    "-------C",
    "--G-B-O-",
    "------Y-",
    "-----R--"};

const char *level_13[8] = {
    "G------R",
    "--------",
    "----B-Y-",
    "------P-",
    "-----C--",
    "--B-O---",
    "R---C-Y-",
    "--------"};

const char *level_14[8] = {
    "--R-----",
    "-----G--",
    "------B-",
    "----Y---",
    "------PC",
    "--B-G---",
    "--------",
    "R---Y-P-"};

const char *level_15[8] = {
    "--R-----",
    "--------",
    "-----GB-",
    "------Y-",
    "----PC--",
    "-------O",
    "----B-RG",
    "----Y---"};

const char *level_16[8] = {
    "R------G",
    "-----B--",
    "-----Y--",
    "--P---C-",
    "B-Y-----",
    "R-P-----",
    "--O-C-G-",
    "--------"};

const char *level_17[8] = {
    "-----R-B",
    "--G-Y-P-",
    "----C---",
    "-----O--",
    "------B-",
    "--------",
    "--R-Y---",
    "--G-----"};

const char *level_18[8] = {
    "R------B",
    "---YPC--",
    "------O-",
    "--------",
    "--G-----",
    "-----B--",
    "--R-Y-PG",
    "----C---"};

const char *level_19[8] = {
    "--RG----",
    "--B-----",
    "----Y-P-",
    "--C-O---",
    "------B-",
    "------P-",
    "--------",
    "R-C-----"};

const char *level_20[8] = {
    "G---R---",
    "--P-B-Y-",
    "--C-----",
    "--O-----",
    "----R---",
    "----B---",
    "P------Y",
    "O-C---G-"};

const char *level_21[8] = {
    "--------",
    "--C----R",
    "-------B",
    "-----Y-Y",
    "--------",
    "---P-O--",
    "----GRBC",
    "----P-O-"};

const char *level_22[8] = {
    "--------",
    "--RGY---",
    "------B-",
    "--C-P---",
    "--O-----",
    "--Y-B---",
    "--R-----",
    "----G-C-"};

const char *level_23[8] = {
    "----R---",
    "--Y----B",
    "--O-C---",
    "--G---P-",
    "--------",
    "--B-----",
    "-----YRG",
    "--------"};

const char *level_24[8] = {
    "-----RGY",
    "-----B-B",
    "---P----",
    "------CY",
    "---O-R--",
    "------B-",
    "--C-P---",
    "--------"};

const char *level_25[8] = {
    "-------R",
    "--B-B---",
    "---G---Y",
    "--P---C-",
    "----RO--",
    "--------",
    "-------B",
    "-----Y-P"};

const char *level_26[8] = {
    "-----R--",
    "------G-",
    "------B-",
    "----Y---",
    "--C-----",
    "--P-B---",
    "--O-----",
    "----R---"};

const char *level_27[8] = {
    "--R-----",
    "--G-----",
    "--BY-BY-",
    "--------",
    "------P-",
    "--C-O---",
    "----P-C-",
    "-------R"};

const char *level_28[8] = {
    "-------R",
    "------GY",
    "--C-B---",
    "------P-",
    "----O-B-",
    "--------",
    "--R-P-GY",
    "----C---"};

const char *level_29[8] = {
    "--------",
    "--R-----",
    "--G----B",
    "--Y-C---",
    "--P-O---",
    "-----B--",
    "--CR-P-G",
    "--O-----"};

const char *level_30[8] = {
    "----R--B",
    "--GY----",
    "----P-C-",
    "----O---",
    "------B-",
    "-----Y-P",
    "--R-----",
    "--------"};

const char *level_31[8] = {
    "R-------",
    "----YCP-",
    "--------",
    "--B-O---",
    "----G---",
    "--R-B-YC",
    "------PO",
    "--------"};

const char *level_32[8] = {
    "-------R",
    "--C----Y",
    "----G---",
    "----B---",
    "P-RGYB--",
    "--------",
    "--------",
    "P-C-----"};

const char *level_33[8] = {
    "--------",
    "--R-----",
    "--C-G-B-",
    "--Y-----",
    "-----P--",
    "------O-",
    "--P-R-O-",
    "----B---"};

const char *level_34[8] = {
    "--------",
    "------RB",
    "-----Y--",
    "--P-C---",
    "-----Y-G",
    "------B-",
    "G---R---",
    "P-C-----"};

const char *level_35[8] = {
    "--------",
    "------RG",
    "--B-Y-B-",
    "------P-",
    "----C---",
    "------O-",
    "--R-P---",
    "----G-Y-"};

const char *level_36[8] = {
    "-----R--",
    "--GB----",
    "-----Y-P",
    "----C---",
    "------BO",
    "--------",
    "--R-----",
    "--G-Y---"};

// Array of all level pointers
const char **all_levels[] = {
    level_01,
    level_02};
const int TOTAL_LEVELS = sizeof(all_levels) / sizeof(all_levels[0]);

// Helper: check if a char is a valid color code (not '-' or 'b')
bool isValidColorChar(char c)
{
  return c != '-' && c != 'b';
}

// Parse a level string array into DotPair array
void parseLevel(const char *level[8], DotPair *outPairs, int *outNumPairs)
{
  int found = 0;
  // For each color, find both positions
  for (char color = 'A'; color <= 'Z'; ++color)
  {
    int count = 0;
    Point pts[2];
    for (int r = 0; r < 8; ++r)
    {
      for (int c = 0; c < 8; ++c)
      {
        if (level[r][c] == color)
        {
          if (count < 2)
          {
            pts[count].r = r;
            pts[count].c = c;
          }
          count++;
        }
      }
    }
    if (count == 2)
    {
      outPairs[found].start = pts[0];
      outPairs[found].end = pts[1];
      outPairs[found].colorCode = color;
      found++;
    }
  }
  // Also check for lowercase (for e.g. 'p', 'o', etc.)
  for (char color = 'a'; color <= 'z'; ++color)
  {
    if (color == 'b')
      continue; // skip black
    int count = 0;
    Point pts[2];
    for (int r = 0; r < 8; ++r)
    {
      for (int c = 0; c < 8; ++c)
      {
        if (level[r][c] == color)
        {
          if (count < 2)
          {
            pts[count].r = r;
            pts[count].c = c;
          }
          count++;
        }
      }
    }
    if (count == 2)
    {
      outPairs[found].start = pts[0];
      outPairs[found].end = pts[1];
      outPairs[found].colorCode = color;
      found++;
    }
  }
  *outNumPairs = found;
}

DotPair currentDotPairs[MAX_DOT_PAIRS];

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

// Font data for 3x5 digits
const byte digits[10][5] = {
    {0b111, 0b101, 0b101, 0b101, 0b111}, // 0
    {0b010, 0b110, 0b010, 0b010, 0b111}, // 1
    {0b111, 0b001, 0b111, 0b100, 0b111}, // 2
    {0b111, 0b001, 0b111, 0b001, 0b111}, // 3
    {0b101, 0b101, 0b111, 0b001, 0b001}, // 4
    {0b111, 0b100, 0b111, 0b001, 0b111}, // 5
    {0b111, 0b100, 0b111, 0b101, 0b111}, // 6
    {0b111, 0b001, 0b010, 0b100, 0b100}, // 7
    {0b111, 0b101, 0b111, 0b101, 0b111}, // 8
    {0b111, 0b101, 0b111, 0b001, 0b111}  // 9
};

void drawDigit(int digit, int c, int r, CRGB color)
{
  for (int i = 0; i < 5; i++)
  { // 5 rows
    byte rowData = digits[digit][i];
    for (int j = 0; j < 3; j++)
    { // 3 columns
      if ((rowData >> (2 - j)) & 1)
      {
        if ((r + i < MATRIX_HEIGHT) && (c + j < MATRIX_WIDTH))
        {
          gameGrid[r + i][c + j] = color;
        }
      }
    }
  }
}

void showLevelNumber(int level)
{
  FastLED.clear();
  // set every pixel to black
  for (int r = 0; r < MATRIX_HEIGHT; r++)
  {
    for (int c = 0; c < MATRIX_WIDTH; c++)
    {
      gameGrid[r][c] = CRGB::Black;
    }
  }
  int tens = level / 10;
  int ones = level % 10;

  // Always show two digits
  drawDigit(tens, 1, 2, CRGB::Red);
  drawDigit(ones, 5, 2, CRGB::Red);
  drawGrid();
  delay(1500);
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
  // delay(00);

  // Sweep through all pixels, turning each one red in sequence
  for (int r = 0; r < MATRIX_HEIGHT; r++)
  {
    for (int c = 0; c < MATRIX_WIDTH; c++)
    {
      gameGrid[r][c] = CRGB::Red;
      drawGrid();
      // delay(100);
    }
  }
}

void loadLevel(int levelNum)
{
  showLevelNumber(levelNum + 1);

  FastLED.clear();

  memset(gameGrid, 0, sizeof(gameGrid)); // Clear the grid memory

  // Parse the level string array into DotPairs
  parseLevel(all_levels[levelNum], currentDotPairs, &numDotPairs);

  for (int i = 0; i < numDotPairs; i++)
  {
    const DotPair p = currentDotPairs[i];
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
      leds[XY(c, r)] = gameGrid[(MATRIX_WIDTH - 1) - c][r];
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
  CRGB activeColor = getColor(currentDotPairs[activeDotIndex].colorCode);
  for (int r = 0; r < MATRIX_HEIGHT; r++)
  {
    for (int c = 0; c < MATRIX_WIDTH; c++)
    {
      if (gameGrid[r][c] == activeColor)
      {
        // Don't erase the start/end points
        bool isEndpoint =
            (r == currentDotPairs[activeDotIndex].start.r &&
             c == currentDotPairs[activeDotIndex].start.c) ||
            (r == currentDotPairs[activeDotIndex].end.r &&
             c == currentDotPairs[activeDotIndex].end.c);
        if (!isEndpoint)
        {
          gameGrid[r][c] = CRGB::Black;
        }
      }
    }
  }
  // Reset cursor to the start of the path
  currentPositions[activeDotIndex] = currentDotPairs[activeDotIndex].start;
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

  detectRotation(xVal, yVal, xDeviation, yDeviation,
                 lastDirection, rotationStep,
                 lastRotationTime, clockwiseCount);

  // The rest of the function is unchanged (original movement logic)
  // Controls are rotated 90 degrees clockwise to match display
  if (xDeviation > yDeviation && xDeviation > 0)
  {
    // Joystick X-axis (L/R) maps to logical Up/Down (dy)
    dy = (xVal < JOYSTICK_DEADZONE ? -1 : 1);
    if (mirror_x)
    {
      dy = -dy;
    }
    dx = 0;
  }
  else if (yDeviation > 0)
  {
    // Joystick Y-axis (U/D) maps to logical Left/Right (dx)
    dx = (yVal < JOYSTICK_DEADZONE ? 1 : -1);
    if (mirror_y)
    {
      dx = -dx;
    }
    dy = 0;
  }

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

  // Boundary check
  if (nextPos.r >= MATRIX_HEIGHT || nextPos.c >= MATRIX_WIDTH)
  {
    Serial.println("Next position out of bounds, returning.");
    return;
  }

  CRGB activeColor = getColor(currentDotPairs[activeDotIndex].colorCode);
  Point endPoint = currentDotPairs[activeDotIndex].end;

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
  Serial.begin(460800);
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
            getColor(currentDotPairs[activeDotIndex].colorCode);
      }
    }
  }

  drawGrid();
}
