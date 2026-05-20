// Display refresh runs on core 1 via loop1(). DO NOT REMOVE setup1/loop1.

#include <Pico_P10.h>
#include <Arial_18.h>
#include <Arial_28.h>
#include <BigDigits32.h>
#include <BigDigits64.h>
#include <ClockFont.h>
#include <ArialNarrow_14.h>

P10Display dmd(7, 10);   // 7 panels wide x 10 panels tall

// ---- Layout constants ----
static const int groupX[]     = {40, 102, 164};
static const int colWidth[]   = {62, 62, 60};
static const int titleY       = 3;
static const int gpLabelY     = 37;
static const int markY        = 64;
static const int mkLabelY     = 88;
static const int timerY       = 132;
static const int timeLabelY   = 138;
static const int displayWidth = 224;   // 7 panels * 32

// ---- Mark countdown state ----
int            markValue[3]    = {10, 10, 10};
unsigned long  markInterval[3] = {3000, 4000, 5000};  // ms between decrements
unsigned long  lastMarkTime[3];
bool           markRunning[3]  = {true, true, true};

// ---- Timer count-up state ----
unsigned long  timerStartMs[3];
bool           timerRunning[3]       = {false, false, false};
unsigned long  timerPausedElapsed[3] = {0, 0, 0};

// ---- Marquee state ----
char           titleBuf[130]   = "1.6 KM RUN HAVE BEEN STARTED";
int            titleTextWidth;
bool           titleNeedsScroll;
int            marqueeX;
unsigned long  lastScrollMs;
static const unsigned long SCROLL_INTERVAL = 30;  // ms per 1-px shift

// ---- Brightness ----
uint8_t        currentBrightness = 255;

// ---- UART receive buffer ----
char           uartBuf[256];
int            uartBufPos = 0;

// ---- Helpers (from Timer.ino) ----
static int measureString(const char *s, const uint8_t *font) {
  int w = 0;
  for (const char *p = s; *p; ++p) w += dmd.charWidth((unsigned char)*p, font) + 1;
  return w > 0 ? w - 1 : 0;
}

static void formatHMS(uint32_t totalSec, char *out) {
  uint32_t h = (totalSec / 3600u) % 100u;
  uint32_t m = (totalSec / 60u) % 60u;
  uint32_t s =  totalSec % 60u;
  out[0] = '0' + (h / 10);
  out[1] = '0' + (h % 10);
  out[2] = ':';
  out[3] = '0' + (m / 10);
  out[4] = '0' + (m % 10);
  out[5] = ':';
  out[6] = '0' + (s / 10);
  out[7] = '0' + (s % 10);
  out[8] = '\0';
}

// ---- UART command processing ----

bool parseGroup(const char *s, int &group) {
  if (s[0] == '*' && s[1] == '\0') { group = -1; return true; }
  if (s[0] >= '0' && s[0] <= '2' && s[1] == '\0') { group = s[0] - '0'; return true; }
  return false;
}

void sendOK(const char *cmd) {
  Serial1.print("OK|");
  Serial1.println(cmd);
}

void sendErr(const char *code, const char *msg) {
  Serial1.print("ERR|");
  Serial1.print(code);
  Serial1.print("|");
  Serial1.println(msg);
}

void recalcTitle() {
  titleTextWidth = measureString(titleBuf, Arial_28);
  titleNeedsScroll = (titleTextWidth > displayWidth);
  marqueeX = displayWidth;
}

void sendState() {
  unsigned long now = millis();
  Serial1.print("STATE|{\"g\":[");
  for (int i = 0; i < 3; i++) {
    if (i) Serial1.print(",");
    unsigned long elapsed;
    if (timerRunning[i])
      elapsed = timerPausedElapsed[i] + (now - timerStartMs[i]);
    else
      elapsed = timerPausedElapsed[i];
    uint32_t tsec = (uint32_t)(elapsed / 1000u);
    Serial1.print("{\"mk\":");
    Serial1.print(markValue[i]);
    Serial1.print(",\"mi\":");
    Serial1.print(markInterval[i]);
    Serial1.print(",\"t\":");
    Serial1.print(tsec);
    Serial1.print(",\"tr\":");
    Serial1.print(timerRunning[i] ? "true" : "false");
    Serial1.print(",\"mr\":");
    Serial1.print(markRunning[i] ? "true" : "false");
    Serial1.print("}");
  }
  Serial1.print("],\"title\":\"");
  // Escape quotes in title
  for (const char *p = titleBuf; *p; p++) {
    if (*p == '"') Serial1.print("\\\"");
    else Serial1.print(*p);
  }
  Serial1.print("\",\"bright\":");
  Serial1.print(currentBrightness);
  Serial1.println("}");
}

void handleCommand(char *line) {
  // Tokenize by '|'
  char *tokens[4];
  int ntok = 0;
  char *tok = strtok(line, "|");
  while (tok && ntok < 4) {
    tokens[ntok++] = tok;
    tok = strtok(NULL, "|");
  }
  if (ntok == 0) return;

  const char *cmd = tokens[0];

  if (strcmp(cmd, "PING") == 0) {
    Serial1.println("PONG");
    return;
  }

  if (strcmp(cmd, "QUERY") == 0) {
    sendState();
    return;
  }

  if (strcmp(cmd, "CLEAR") == 0) {
    for (int i = 0; i < 3; i++) {
      timerRunning[i] = false;
      timerPausedElapsed[i] = 0;
      markRunning[i] = false;
      markValue[i] = 0;
    }
    sendOK("CLEAR");
    return;
  }

  if (strcmp(cmd, "BRIGHT") == 0) {
    if (ntok < 2) { sendErr("E03", "missing value"); return; }
    long val = strtol(tokens[1], NULL, 10);
    if (val < 0 || val > 255) { sendErr("E03", "brightness 0-255"); return; }
    currentBrightness = (uint8_t)val;
    dmd.setBrightness(currentBrightness);
    sendOK("BRIGHT");
    return;
  }

  if (strcmp(cmd, "TITLE") == 0) {
    if (ntok < 2) { sendErr("E03", "missing text"); return; }
    if (strlen(tokens[1]) > 128) { sendErr("E04", "title too long"); return; }
    strncpy(titleBuf, tokens[1], 129);
    titleBuf[129] = '\0';
    recalcTitle();
    sendOK("TITLE");
    return;
  }

  // Commands that require a group argument
  if (ntok < 2) { sendErr("E02", "missing group"); return; }
  int group;
  if (!parseGroup(tokens[1], group)) { sendErr("E02", "bad group"); return; }

  int start = (group == -1) ? 0 : group;
  int end   = (group == -1) ? 3 : group + 1;
  unsigned long now = millis();

  if (strcmp(cmd, "TSTART") == 0) {
    for (int i = start; i < end; i++) {
      if (!timerRunning[i]) {
        timerStartMs[i] = now;
        timerRunning[i] = true;
      }
    }
    sendOK("TSTART");
  } else if (strcmp(cmd, "TSTOP") == 0) {
    for (int i = start; i < end; i++) {
      if (timerRunning[i]) {
        timerPausedElapsed[i] += (now - timerStartMs[i]);
        timerRunning[i] = false;
      }
    }
    sendOK("TSTOP");
  } else if (strcmp(cmd, "TRESET") == 0) {
    for (int i = start; i < end; i++) {
      timerRunning[i] = false;
      timerPausedElapsed[i] = 0;
    }
    sendOK("TRESET");
  } else if (strcmp(cmd, "TSET") == 0) {
    if (ntok < 3) { sendErr("E03", "missing seconds"); return; }
    long secs = strtol(tokens[2], NULL, 10);
    if (secs < 0) { sendErr("E03", "bad value"); return; }
    for (int i = start; i < end; i++) {
      timerPausedElapsed[i] = (unsigned long)secs * 1000UL;
      if (timerRunning[i]) timerStartMs[i] = now;
    }
    sendOK("TSET");
  } else if (strcmp(cmd, "MSET") == 0) {
    if (ntok < 3) { sendErr("E03", "missing value"); return; }
    long val = strtol(tokens[2], NULL, 10);
    if (val < 0 || val > 99) { sendErr("E03", "mark 0-99"); return; }
    for (int i = start; i < end; i++) markValue[i] = (int)val;
    sendOK("MSET");
  } else if (strcmp(cmd, "MINT") == 0) {
    if (ntok < 3) { sendErr("E03", "missing ms"); return; }
    long val = strtol(tokens[2], NULL, 10);
    if (val <= 0) { sendErr("E03", "bad interval"); return; }
    for (int i = start; i < end; i++) markInterval[i] = (unsigned long)val;
    sendOK("MINT");
  } else if (strcmp(cmd, "MSTART") == 0) {
    for (int i = start; i < end; i++) {
      if (!markRunning[i]) {
        lastMarkTime[i] = now;
        markRunning[i] = true;
      }
    }
    sendOK("MSTART");
  } else if (strcmp(cmd, "MSTOP") == 0) {
    for (int i = start; i < end; i++) markRunning[i] = false;
    sendOK("MSTOP");
  } else if (strcmp(cmd, "MRESET") == 0) {
    if (ntok < 3) { sendErr("E03", "missing value"); return; }
    long val = strtol(tokens[2], NULL, 10);
    if (val < 0 || val > 99) { sendErr("E03", "mark 0-99"); return; }
    for (int i = start; i < end; i++) {
      markValue[i] = (int)val;
      lastMarkTime[i] = now;
      markRunning[i] = true;
    }
    sendOK("MRESET");
  } else {
    sendErr("E01", "unknown command");
  }
}

void processUart() {
  while (Serial1.available()) {
    char c = Serial1.read();
    if (c == '\n' || c == '\r') {
      if (uartBufPos > 0) {
        uartBuf[uartBufPos] = '\0';
        handleCommand(uartBuf);
        uartBufPos = 0;
      }
    } else if (uartBufPos < (int)sizeof(uartBuf) - 1) {
      uartBuf[uartBufPos++] = c;
    }
  }
}

// ---- Core 0: your sketch ----
void setup() {
  // UART for Pi 3B communication
  Serial1.setRX(1);  // GP1
  Serial1.setTX(0);  // GP0
  Serial1.begin(115200);

  dmd.begin();
  dmd.setOEActiveHigh(true);
  dmd.setBrightness(255);
  dmd.setDoubleBuffered(true);

  // Measure title and decide scrolling
  recalcTitle();
  marqueeX = displayWidth;  // start off-screen right
  lastScrollMs = millis();

  // Initialize mark countdowns and timers
  unsigned long now = millis();
  for (int i = 0; i < 3; i++) {
    lastMarkTime[i] = now;
    timerStartMs[i] = now;
  }
}

void loop() {
  processUart();

  unsigned long now = millis();

  // ---- Update mark countdowns ----
  for (int i = 0; i < 3; i++) {
    if (markRunning[i] && markValue[i] > 0 && (now - lastMarkTime[i] >= markInterval[i])) {
      markValue[i]--;
      lastMarkTime[i] = now;
    }
  }

  // ---- Update marquee position ----
  if (titleNeedsScroll && (now - lastScrollMs >= SCROLL_INTERVAL)) {
    marqueeX--;
    if (marqueeX < -titleTextWidth) marqueeX = displayWidth;
    lastScrollMs = now;
  }

  // ---- Draw frame into back buffer ----
  dmd.clearScreen(true);

  // Title
  if (titleNeedsScroll) {
    dmd.drawString(marqueeX, titleY, titleBuf, -1, GRAPHICS_NORMAL, Arial_28);
  } else {
    int x = (displayWidth - titleTextWidth) / 2;
    dmd.drawString(x, titleY, titleBuf, -1, GRAPHICS_NORMAL, Arial_28);
  }

  // Sidebar labels
  dmd.drawString(2, mkLabelY, "MK", -1, GRAPHICS_NORMAL, Arial_18);
  dmd.drawString(2, timeLabelY, "TIME", -1, GRAPHICS_NORMAL, ArialNarrow_14);

  // 3 groups
  char buf[9];
  const char *gpLabels[] = {"GP1", "GP2", "GP3"};
  for (int i = 0; i < 3; i++) {
    // GP label (centered in column)
    int gpW = measureString(gpLabels[i], Arial_28);
    int gpX = groupX[i] + (colWidth[i] - gpW) / 2;
    dmd.drawString(gpX, gpLabelY, gpLabels[i], -1, GRAPHICS_NORMAL, Arial_28);

    // Mark value (centered in column; use BigDigits64 for single digits)
    char markBuf[4];
    snprintf(markBuf, sizeof(markBuf), "%d", markValue[i]);
    bool singleDigit = (markValue[i] <= 9);
    const uint8_t *markFont = singleDigit ? BigDigits64 : BigDigits32;
    int mkW = measureString(markBuf, markFont);
    int mkX = groupX[i] + (colWidth[i] - mkW) / 2;
    dmd.drawString(mkX, markY, markBuf, -1, GRAPHICS_NORMAL, markFont);

    // Timer (centered in column)
    unsigned long elapsed;
    if (timerRunning[i])
      elapsed = timerPausedElapsed[i] + (now - timerStartMs[i]);
    else
      elapsed = timerPausedElapsed[i];
    uint32_t tsec = (uint32_t)(elapsed / 1000u);
    formatHMS(tsec, buf);
    int tW = measureString(buf, ClockFont);
    int tX = groupX[i] + (colWidth[i] - tW) / 2;
    dmd.drawString(tX, timerY, buf, -1, GRAPHICS_NORMAL, ClockFont);
  }

  // Swap front/back buffers
  dmd.swapBuffers();

  delay(20);
}

// ---- Core 1: display refresh (REQUIRED) ----
void setup1() {}
void loop1() {
  dmd.scanDisplay();
}
