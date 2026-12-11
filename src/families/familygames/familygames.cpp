#include "families/familygames/familygames.hpp"

namespace ct::family {

std::string listCards(const std::vector<Card>& cs) {
    std::string s;
    for (size_t i = 0; i < cs.size(); ++i) s += (i ? (i + 1 == cs.size() ? " and " : ", ") : "") + cardName(cs[i]);
    return s;
}

std::string listNames(const Match& m, const std::vector<int>& seats) {
    std::string s;
    for (size_t i = 0; i < seats.size(); ++i)
        s += (i ? (i + 1 == seats.size() ? " and " : ", ") : "") + m.seatName(seats[i]);
    return s;
}

std::string cardCount(int n) { return countOf(n, "card"); }

std::string wentOut(int order) {
    const int t = order % 100;
    const char* end = t >= 11 && t <= 13 ? "th" : order % 10 == 1 ? "st" : order % 10 == 2 ? "nd" : order % 10 == 3 ? "rd" : "th";
    return "went out " + std::to_string(order) + end;
}

PileSpot pileSpot(int seat, int viewer, int seats) {
    const SeatPlace sp = seatPlace(seat, viewer < 0 ? 0 : viewer, seats);
    PileSpot p{};
    p.side = sp.side;
    switch (sp.side) {
    case 0: // the viewer: the pile below the button row, the plate to its left
        p.px = kScreenW / 2 - kCardW / 2;
        p.py = 560;
        p.tx = kScreenW / 2 - 170;
        p.ty = 610;
        p.cx = kScreenW / 2 - kCardW / 2;
        p.cy = 375;
        break;
    case 2: // across the table: the pile at the top, the plate to its left
        p.px = sp.x - kCardW / 2;
        p.py = 50;
        p.tx = sp.x - 170;
        p.ty = 100;
        p.cx = sp.x - kCardW / 2;
        p.cy = 185;
        if (seats > 4) { // several across the top: the plate goes under the pile
            p.tx = sp.x;
            p.ty = 170;
            p.cy = 200;
        }
        break;
    case 1: // left
        p.px = sp.x - kCardW / 2;
        p.py = sp.y - 20;
        p.tx = sp.x;
        p.ty = sp.y - 50;
        p.cx = 300;
        p.cy = sp.y - 20;
        break;
    default: // right
        p.px = sp.x - kCardW / 2;
        p.py = sp.y - 20;
        p.tx = sp.x;
        p.ty = sp.y - 50;
        p.cx = p.px - 20 - 230; // the played cards fan out towards the pile, keeping clear of it
        p.cy = sp.y - 20;
        break;
    }
    return p;
}

Zone pileZone(int id, const std::vector<Card>& pile, bool ownerViews, const PileSpot& sp, const std::string& label) {
    Zone z;
    z.id = id;
    z.lay = Lay::Pile;
    z.x = sp.px;
    z.y = sp.py;
    z.label = label;
    z.showEmpty = true;
    z.target = true;
    // Only the top card matters for drawing: a stack of face-down cards. The
    // top one (last in the zone) is face down for its owner too: you see a
    // card only when you turn it.
    if (!pile.empty()) {
        if (pile.size() > 1) z.cards.push_back(SceneCard{kNoCard, false});
        (void)ownerViews; // nobody sees an unturned card, its owner included
        z.cards.push_back(SceneCard{kNoCard, false});
    }
    z.count = static_cast<int>(pile.size());
    return z;
}

} // namespace ct::family
