// SPDX-License-Identifier: GPL-3.0
#pragma once

namespace FullDex {
enum Scene {
    Top,
    Field,
    Party,
    Pair,
    Bottom,
    YesNo,
    Ball,
    First,
    Commands,
    Moves,
    Arena,
    Starter,
    Registration,
    Launch,
    Bag,
    PC,
    Map,
    Gear,
    FieldChoice
};

// A scene belongs to one frame. SoulSilver falls back to both screens
// between applications, while Platinum normally presents the top screen.
constexpr Scene resolveScene(Scene scene, bool current, bool wideSoulSilver) {
    return current ? scene : (wideSoulSilver ? Pair : Top);
}

constexpr bool acceptScene(Scene previous, Scene next, bool current) {
    return !current || (previous != Registration && (previous != Bottom || next < First));
}

constexpr bool needsOnlyTop(Scene scene, bool hasSlice, bool menuOpen) {
    if (menuOpen)
        return false;
    return hasSlice || scene == Registration || scene == Top || scene == Field || scene == Starter ||
           scene == Arena || scene == Party;
}
} // namespace FullDex
