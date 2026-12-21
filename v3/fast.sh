~/gcc-17-install/bin/g++ src/main.cpp src/Engine.cpp -std=c++23 -Wall -Wextra -Werror -fconstexpr-ops-limit=999999999 -O3 -flto -fno-exceptions -mcx16 -march=native -latomic -m128bit-atomic -o engine
