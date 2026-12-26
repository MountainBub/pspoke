#pragma once
// One-based links keep the empty queue zero-initialized. Links stay with
// their table slots when a geometry record moves between caches.
template <unsigned Slots> struct GeometryLRU {
    static_assert(Slots < 65536);
    struct Link {
        unsigned short prev, next;
    };
    Link links[Slots]{};
    unsigned short first = 0, last = 0;

    unsigned oldest() const {
        return first ? first - 1u : Slots;
    }

    void remove(unsigned slot) {
        Link &l = links[slot];
        if (l.prev)
            links[l.prev - 1].next = l.next;
        else
            first = l.next;
        if (l.next)
            links[l.next - 1].prev = l.prev;
        else
            last = l.prev;
        l = {};
    }

    void append(unsigned slot) {
        links[slot] = {last, 0};
        if (last)
            links[last - 1].next = slot + 1;
        else
            first = slot + 1;
        last = slot + 1;
    }

    void touch(unsigned slot) {
        if (last == slot + 1)
            return;
        remove(slot);
        append(slot);
    }
};
