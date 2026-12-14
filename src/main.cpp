#include "ui/app.h"

int main(int, char**) {
    App app;
    if (!app.init()) return 1;
    app.run();
    return 0;
}
