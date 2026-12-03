## insert `main` README.md but for experemental qt ui here lol
yea pretty much no changes other than install + ui *(SUPER BUGGY!!!)*
## Install
```sh
git clone -b qt-test https://github.com/epicneco/lemonyde/
cd lemonyde
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/lemonyde
```
this is _**NOT**_ recommended to use normally. Use this ONLY if you want to test the ui. Otherwise use the [main version](https://github.com/epicneco/lemonyde)
