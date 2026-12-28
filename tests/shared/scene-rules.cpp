#include "../../port/native-stack-render/scene_rules.h"

using namespace FullDex;
static_assert(resolveScene(Bag, false, true) == Pair);
static_assert(resolveScene(Bag, false, false) == Top);
static_assert(resolveScene(Bag, true, true) == Bag);
static_assert(!acceptScene(Registration, Field, true));
static_assert(!acceptScene(Bottom, Commands, true));
static_assert(acceptScene(Bottom, Commands, false));
static_assert(acceptScene(Bottom, Party, true));
static_assert(!needsOnlyTop(Field, true, true));
static_assert(needsOnlyTop(Field, false, false));
static_assert(!needsOnlyTop(Pair, false, false));
static_assert(needsOnlyTop(Pair, true, false));

int main() {}
