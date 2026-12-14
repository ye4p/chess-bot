g++ src/main.cpp src/Engine.cpp -std=c++23 -Wall -Wextra -Werror -fconstexpr-ops-limit=999999999 -O3 -march=native -flto -fno-exceptions -fno-rtti -fprofile-use -fprofile-correction -o engine
