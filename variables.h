#define IS_AP
#define CW_KEY      13
#define CW_TONE     14

const char *ssid = "CW DEMO 1"; // The name of the Wi-Fi network that will be created
const char *password = "thereisnospoon";   // The password required to connect to it, leave blank for an open network

const char *id = "1"; // ID of the Unit, 1 is the AP
const char *version = "v1.0.2"; // Version Line

/*-------------------Leaderboard--------------------*/
// PIN needed on the web page to clear the leaderboard (change before each event if you like)
const char *leaderboardPin = "1234";

/*-----------------------OTA------------------------*/
const char *OTAName = "CWOTA";
const char *OTAPassword = "CWOTA";

/*------------------ CW Variables ------------------*/
// Debounce Variables
byte lastKeyState = LOW;
unsigned long debounceDuration = 20; // millis
unsigned long lastTimeKeyStateChanged = 0;
// CW timing is adaptive - see the ADAPTIVE_SPEED section in cw.h

bool bootupStart = true;
bool buttonPressed = false;
bool buttonHeld = false;
bool debounced = false;


char json[] = "{\".-\":\"a\",\"-...\":\"b\",\"-.-.\":\"c\",\"-..\":\"d\",\".\":\"e\",\"..-.\":\"f\",\"--.\":\"g\",\"....\":\"h\",\"..\":\"i\",\".---\":\"j\",\"-.-\":\"k\",\".-..\":\"l\",\"--\":\"m\",\"-.\":\"n\",\"---\":\"o\",\".--.\":\"p\",\"--.-\":\"q\",\".-.\":\"r\",\"...\":\"s\",\"-\":\"t\",\"..-\":\"u\",\"...-\":\"v\",\".--\":\"w\",\"-..-\":\"x\",\"-.--\":\"y\",\"--..\":\"z\",\".----\":\"1\",\"..---\":\"2\",\"...--\":\"3\",\"....-\":\"4\",\".....\":\"5\",\"-....\":\"6\",\"--...\":\"7\",\"---..\":\"8\",\"----.\":\"9\",\"-----\":\"0\",\"--..--\":\",\",\".-.-.-\":\".\",\"..--..\":\"?\",\"-.-.-.\":\";\",\"---...\":\":\",\"-..-.\":\"/\",\"-....-\":\"-\",\".----.\":\"'\",\"-.--.\":\"(\",\"-.--.-\":\")\",\"..--.-\":\"_\",\".--.-.\":\"@\",\"-.-.--\":\"!\",\".-...\":\"&\",\"-...-\":\"=\",\".-.-.\":\"+\",\"...-..-\":\"$\",\".-..-.\":\"\\\"\",\"..--\":\" \"}";
String cBuffer = "";
String wBuffer = "";