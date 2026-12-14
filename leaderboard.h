/*_____________________________________________________LEADERBOARD__________________________________________________________
  Scores are kept on the Pico (LittleFS /leaderboard.json) so they survive page reloads and reboots.
  The web page talks to it with:
    GET  /api/leaderboard                         -> {"board":[{"n":"AVA","p":120,"a":100,"w":12}, ...]}  (top 10)
    POST /api/leaderboard/add    name, acc, wpm   -> {"rank":3,"total":17,"board":[...]}
    POST /api/leaderboard/reset  pin              -> 200 OK, or 403 if the PIN is wrong
  Points = accuracy % x speed (WPM) / 10, so 100% at 12 WPM = 120 points.
  NOTE: uploading the data folder to LittleFS from the IDE wipes the leaderboard too.
____________________________________________________________________________________________________________________________*/
#include <WebServer.h>
#include <LittleFS.h>

extern WebServer server;  // defined in the .ino

const char *LEADERBOARD_FILE = "/leaderboard.json";
const int MAX_SCORES = 50;   // scores kept (ranks counted among these)
const int SHOW_SCORES = 10;  // scores sent to the page
const int MAX_NAME = 12;

struct ScoreEntry {
  char name[MAX_NAME + 1];
  uint8_t acc;     // accuracy %
  uint8_t wpm;     // average speed
  uint16_t points;
};

ScoreEntry scores[MAX_SCORES];
int scoreCount = 0;
unsigned long lastPinFail = 0;

void saveLeaderboard() {
  JsonDocument d;
  JsonArray arr = d.to<JsonArray>();
  for (int i = 0; i < scoreCount; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["n"] = scores[i].name;
    o["a"] = scores[i].acc;
    o["w"] = scores[i].wpm;
    o["p"] = scores[i].points;
  }
  File f = LittleFS.open(LEADERBOARD_FILE, "w");
  if (f) {
    serializeJson(d, f);
    f.close();
  }
}

void loadLeaderboard() {
  scoreCount = 0;
  File f = LittleFS.open(LEADERBOARD_FILE, "r");
  if (!f) return;
  JsonDocument d;
  if (!deserializeJson(d, f)) {
    for (JsonObject o : d.as<JsonArray>()) {
      if (scoreCount >= MAX_SCORES) break;
      ScoreEntry &e = scores[scoreCount++];
      strlcpy(e.name, o["n"] | "?", sizeof(e.name));
      e.acc = o["a"] | 0;
      e.wpm = o["w"] | 0;
      e.points = o["p"] | 0;
    }
  }
  f.close();
}

// Keep only plain, safe characters in names (letters, digits, space, a few marks)
String cleanName(String raw) {
  String out = "";
  for (unsigned int i = 0; i < raw.length() && out.length() < MAX_NAME; i++) {
    char c = raw[i];
    if (isalnum(c) || c == ' ' || c == '-' || c == '.' || c == '!') out += c;
  }
  out.trim();
  out.toUpperCase();
  return out.length() ? out : String("PLAYER");
}

void sendBoard(int rank) {
  JsonDocument d;
  if (rank >= 0) {
    d["rank"] = rank;
    d["total"] = scoreCount;
  }
  JsonArray arr = d["board"].to<JsonArray>();
  for (int i = 0; i < scoreCount && i < SHOW_SCORES; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["n"] = scores[i].name;
    o["a"] = scores[i].acc;
    o["w"] = scores[i].wpm;
    o["p"] = scores[i].points;
  }
  String body;
  serializeJson(d, body);
  server.send(200, "application/json", body);
}

void handleLeaderboardGet() {
  sendBoard(-1);
}

void handleLeaderboardAdd() {
  int acc = constrain(server.arg("acc").toInt(), 0, 100);
  int wpm = constrain(server.arg("wpm").toInt(), 0, 60);
  ScoreEntry e;
  strlcpy(e.name, cleanName(server.arg("name")).c_str(), sizeof(e.name));
  e.acc = acc;
  e.wpm = wpm;
  e.points = (acc * wpm + 5) / 10;

  // Insert sorted by points (ties: earlier score stays ahead)
  int pos = 0;
  while (pos < scoreCount && scores[pos].points >= e.points) pos++;
  if (pos >= MAX_SCORES) {
    sendBoard(pos + 1);   // didn't make the stored list, still report a rank
    return;
  }
  if (scoreCount < MAX_SCORES) scoreCount++;
  for (int i = scoreCount - 1; i > pos; i--) scores[i] = scores[i - 1];
  scores[pos] = e;
  saveLeaderboard();
  sendBoard(pos + 1);
}

void handleLeaderboardReset() {
  // Slow down PIN guessing: one try every 3 seconds after a wrong PIN
  if (lastPinFail != 0 && millis() - lastPinFail < 3000) {
    server.send(429, "text/plain", "Wait a moment and try again");
    return;
  }
  if (server.arg("pin") != leaderboardPin) {
    lastPinFail = millis();
    server.send(403, "text/plain", "Wrong PIN");
    return;
  }
  lastPinFail = 0;
  scoreCount = 0;
  saveLeaderboard();
  Serial.println("Leaderboard reset.");
  sendBoard(-1);
}

void startLeaderboard() {
  loadLeaderboard();
  server.on("/api/leaderboard", HTTP_GET, handleLeaderboardGet);
  server.on("/api/leaderboard/add", HTTP_POST, handleLeaderboardAdd);
  server.on("/api/leaderboard/reset", HTTP_POST, handleLeaderboardReset);
  Serial.printf("Leaderboard loaded: %d scores\r\n", scoreCount);
}
