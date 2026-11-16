#include "parser.h"
#include <stdio.h>


int main() {
    int result = parse();
    if (result != 0) {
        return result;
    }

    return 0;
}
