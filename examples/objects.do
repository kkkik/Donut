class Counter {
    private count: int 0,
    def<add>(amount): {
        self->count: self->count + amount,
        return self->count
    }
},
class PairCounter extends Counter {
    def<step>(): { return self->add(2) }
},
counter: PairCounter(),
counter->step(),
print(counter->step())
