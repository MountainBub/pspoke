#include <algorithm>
#include <cassert>
#include <random>
#include <vector>
#include "../../port/native-stack-render/geometry_lru.h"

template <unsigned N> void checkQueue() {
    GeometryLRU<N> queue;
    std::vector<unsigned> reference;
    std::mt19937 random(133);
    for (unsigned i = 0; i < 100000; i++) {
        unsigned slot = random() % N;
        auto it = std::find(reference.begin(), reference.end(), slot);
        if (it == reference.end()) {
            queue.append(slot);
            reference.push_back(slot);
        } else {
            reference.erase(it);
            if (random() % 3) {
                queue.touch(slot);
                reference.push_back(slot);
            } else {
                queue.remove(slot);
            }
        }
        assert(queue.oldest() == (reference.empty() ? N : reference.front()));
        assert(queue.last == (reference.empty() ? 0 : reference.back() + 1));
    }
    for (auto slot : reference) {
        assert(queue.oldest() == slot);
        queue.remove(slot);
    }
    assert(queue.oldest() == N && !queue.last);
}

int main() {
    checkQueue<1>();
    checkQueue<512>();
    checkQueue<1024>();
}
