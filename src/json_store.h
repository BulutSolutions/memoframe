#pragma once

#include <ArduinoJson.h>

// Callers must serialize access to LittleFS across each complete operation.
bool json_store_recover(const char* path);
bool json_store_write_atomic(const char* path, const JsonDocument& doc);
bool json_store_read(const char* path, JsonDocument& doc);
bool json_store_read_unrecovered(const char* path, JsonDocument& doc);
