/* Same decision function for the mouse hook and the portable tests. */
typedef struct { unsigned lastUp; int cooldown, down, ignored; } Button;
static int filter(Button *b, int press, unsigned now, unsigned gap) {
    if (press) {
        if (b->down) return 1;
        if (b->cooldown && now - b->lastUp < gap) {
            b->ignored = 1;
            return 1;
        }
        b->ignored = 0;
        b->down = 1;
        b->cooldown = 0;
        return 0;
    }
    if (b->ignored) {
        b->ignored = 0;
        /* A discarded echo must not restart the lockout. */
        return 1;
    }
    if (b->down) {
        b->down = 0;
        b->cooldown = 1;
        b->lastUp = now;
    }
    return 0;
}
