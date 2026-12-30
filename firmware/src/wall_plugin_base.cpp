
#include "PluginManager.h"

Plugin::Plugin() : id(-1) {}
void Plugin::setId(int value) { id = value; }
int Plugin::getId() const { return id; }
void Plugin::teardown() {}
void Plugin::loop() {}
void Plugin::websocketHook(JsonDocument &request) {}
