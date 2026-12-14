#include "agent.h"

namespace {
home_agent::Agent agent;
}

void setup() {
  agent.setup();
}

void loop() {
  agent.loop();
}
