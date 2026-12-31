#pragma once

#include <stdint.h>
#include <stdbool.h>

typedef enum State {
  SPECTRUM,
  FREQ_INPUT,
  STILL,
  LOOT,//
} State;

bool isBlacklisted(uint32_t f);
extern State currentState;
extern bool Turbo;
extern bool isInitialized;
extern bool isListening;
extern bool reloadNames;
extern char currentName[10];
extern uint16_t currentChan;
extern uint32_t fTx;
void APP_RunSpectrum(void);
void ApplyLootSpectrum(uint8_t num);
void NextScanStep(void);
void UpdateFreqChangeStep(bool inc);
void findNames(uint32_t *f);
