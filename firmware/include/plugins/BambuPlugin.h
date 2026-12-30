
#pragma once
#include "PluginManager.h"

class BambuPlugin : public Plugin {
public:
    void setup() override;
    void loop() override;
    const char* getName() const override {
        return "Bambu Print";
    }
};

void wallBambuLoop();

String gregStatusJson();
