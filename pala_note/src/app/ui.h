#pragma once

#include <Arduino.h>

// The device UI intentionally exposes only Record, Ask, processing, answer,
// Companion, error, and sleep. Organization belongs to the Web Companion.
void showIdle(int pendingCount = 0, int batteryPercent = -1);
void showTodayAgenda(bool events, int page = 0);
int todayAgendaPageCount(bool events);
// Recording behind an agenda page (the task/event's source note, or the
// audio-only page's note), or -1 when the page has nothing to play.
int agendaPageRecording(bool events, int page);
// "02 DEC 14:05" in local time, or "#012" when the time is unknown.
String recordingDateLabel(int num);
// full: first frame (normal refresh); otherwise a fast partial refresh.
void showRecordingPlayback(const String& when, uint32_t elapsedMs, uint32_t totalMs,
                           bool paused, bool full);
void showRecording();
void showRecordingProgress(uint32_t elapsedMs, int moments);
void showSaved(int noteNumber);
void showMemoryProcessing(int noteNumber, const char* phase);
void showBacklogProcessing(int completed, int total, const char* phase);
void showAskListening();
void showAskThinking();
void showAskProgress(const char* action, const char* object = nullptr);
void showAskSpeaking(const String& answer, int sourceCount);
int askAnswerPageCount(const String& answer);
void showAskSpeakingPage(const String& answer, int sourceCount, int page);
void showTransferConnecting();
void showTransferMode(const char* ip, const char* apPassword = nullptr);
void showVolumeSetting(int percent);
void showSetupRequired();
void showError(const char* message);
void showSleepLocked();
void showUltraSleepScreen();
