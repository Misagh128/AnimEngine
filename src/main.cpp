#include "core/Engine.h"

int main() {
    Engine engine;
    if (!engine.init("AnimEngine")) return -1;
    engine.run();
    engine.shutdown();
    return 0;
}
