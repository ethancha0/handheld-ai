#pragma once

bool record();
bool recordQuestion(const char* path, int holdPin);
bool playWavFile(const char* path);
// Plays /notes/note_NNN.wav with a progress screen. Bottom button pauses and
// resumes, top button stops. Returns false if the file could not be played.
bool playNoteRecording(int noteNum);
