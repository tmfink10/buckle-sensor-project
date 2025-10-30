#include <vector>
#include <SPI.h>
#include <LittleFS.h>
#include <AudioTools.h>
#include <AudioTools/Disk/AudioSourceLittleFS.h>
#include <AudioTools/AudioCodecs/CodecMP3Helix.h>

// ==== I2S pins ====
#define MAX_BCK_PIN       5
#define MAX_DIN_PIN       4
#define MAX_WS_PIN        6
#define MAX_SDMODE_PIN    7

// ==== Sensors ====
const int DOOR_SENSOR_PIN   = 10;
const int BUCKLE_SENSOR_PIN = 11;
int door_open = 0;

// ==== Audio source / player ====
const char *startFilePath="/music/";
const char* ext="mp3";
AudioSourceLittleFS source(startFilePath, ext);
I2SStream i2s;
MP3DecoderHelix decoder;
AudioPlayer player(source, i2s, decoder);

// ==== Audio files ====
const char* FILE_CHIME      = "/music/chime.mp3";
const char* FILE_LOWBAT     = "/music/lowbat.mp3";
const char* FILE_CONNECTED  = "/music/connected.mp3";

void printMetaData(MetaDataType type, const char* str, int len){
  Serial.print("==> ");
  Serial.print(toStr(type));
  Serial.print(": ");
  Serial.println(str);
}

// ---- Helper: play a single file once, by path ----
void playOnce(const char* path) {
  player.setAutoNext(false);        // don't roll to next file
  player.setPath(path);             // pick exact file by path
  player.play();
  while (player.copy()) {
    // copy() pumps data from source->decoder->i2s
    delay(1); // yield without starving the I2S task
  }
  player.stop();
}

void setup() {
  Serial.begin(115200);
  AudioToolsLogger.begin(Serial, AudioToolsLogLevel::Info);

  // Mount FS
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS mount failed");
    while (true) { delay(1000); }
  }

  // Basic GPIO setup
  pinMode(DOOR_SENSOR_PIN,   INPUT);
  pinMode(BUCKLE_SENSOR_PIN, INPUT);

  // I2S output
  auto cfg = i2s.defaultConfig(TX_MODE);
  cfg.pin_bck = 5;
  cfg.pin_ws = 6;
  cfg.pin_data = 4;
  i2s.begin(cfg);

  // Player
  player.setMetadataCallback(printMetaData);
  player.begin();
}

void loop()
{
  playOnce(FILE_CHIME);
  // This just prevents anything from happening if there's no child buckled in
  while (digitalRead(BUCKLE_SENSOR_PIN) == HIGH){
    delay(1000);      
  }

  playOnce(FILE_CONNECTED);

  // This holds the program in this block while the child is buckled in
  while (digitalRead(BUCKLE_SENSOR_PIN) == LOW){
    // Because I alarm off of door openings, if the door is closed (LOW) I wait here for it to open. The second half is to make sure the child is still buckled in.
    while (digitalRead(DOOR_SENSOR_PIN) == LOW && digitalRead(BUCKLE_SENSOR_PIN) == LOW){
      delay(100);
    }
    // When the door opens (HIGH), I increment the door_open counter and see if it's equal to 2. 2 is the magic number because it has to be opened once to get in and then the second time to get out.
    if (digitalRead(DOOR_SENSOR_PIN) == HIGH){
      door_open++;
      if (door_open == 2){
        // I reset the counter to 1 here in case the child isn't taken out intentionally, like if they're grabbing the mail or something. 
        // In that case, I want to alert again when the door is opened, even if they're getting back in because I can't know if they will or won't choose to close the door during their task.
        door_open = 1;
        playOnce(FILE_CHIME);
        }
      }

    // This holds the progam here until the door closes again. The second half is to make sure the child is still buckled in.
    while (digitalRead(DOOR_SENSOR_PIN) == HIGH && digitalRead(BUCKLE_SENSOR_PIN) == LOW){
      delay(100);
    }
  }

  // I reset the door_open counter to 0 because the only way to get here is to unbuckle the child, so it's taking the program back to its starting state.
  door_open = 0;
}
