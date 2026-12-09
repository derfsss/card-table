#include "cards/table.hpp"

#include <algorithm>
#include <cmath>

namespace ct {

std::vector<Card> sortedBySuits(const std::vector<Card>& hand, const int suitOrder[4], bool aceHigh) {
    std::vector<Card> v = hand;
    auto key = [&](Card c) {
        if (isJoker(c)) return 1000;
        int pos = 0;
        for (int i = 0; i < 4; ++i)
            if (suitOrder[i] == suitOf(c)) pos = i;
        return pos * 20 + (aceHigh ? rankOf(c) : lowRank(c));
    };
    std::stable_sort(v.begin(), v.end(), [&](Card a, Card b) { return key(a) < key(b); });
    return v;
}

std::vector<Card> sortedHand(const std::vector<Card>& hand, int ace) {
    static const int order[4] = {kClubs, kDiamonds, kSpades, kHearts};
    return sortedBySuits(hand, order, ace == kAce);
}

bool isSelected(const std::vector<Pick>& sel, int zone, int index) {
    for (const Pick& p : sel)
        if (p.kind == Pick::CardPick && p.zone == zone && p.index == index) return true;
    return false;
}

void toggle(std::vector<Pick>& sel, const Pick& p, size_t max) {
    for (size_t i = 0; i < sel.size(); ++i)
        if (sel[i] == p) {
            sel.erase(sel.begin() + static_cast<long>(i));
            return;
        }
    if (sel.size() < max) sel.push_back(p);
}

std::vector<Card> selectedCards(const std::vector<Pick>& sel, int zone, const std::vector<Card>& shown) {
    std::vector<Card> out;
    for (const Pick& p : sel)
        if (p.kind == Pick::CardPick && p.zone == zone && p.index >= 0 && p.index < static_cast<int>(shown.size()))
            out.push_back(shown[static_cast<size_t>(p.index)]);
    return out;
}

bool hasCard(const std::vector<Card>& hand, Card c) { return std::find(hand.begin(), hand.end(), c) != hand.end(); }

bool hasAll(const std::vector<Card>& hand, const std::vector<Card>& cards) {
    std::vector<Card> h = hand;
    return removeCards(h, cards);
}

bool removeCards(std::vector<Card>& hand, const std::vector<Card>& cards) {
    std::vector<Card> h = hand;
    for (Card c : cards) {
        auto it = std::find(h.begin(), h.end(), c);
        if (it == h.end()) return false;
        h.erase(it);
    }
    hand = h;
    return true;
}

Zone handZone(const std::vector<Card>& shown, const std::function<bool(Card)>& playable, const std::vector<Pick>& sel,
              float maxWidth) {
    Zone z;
    z.id = kZoneHand;
    z.lay = Lay::Fan;
    const int n = static_cast<int>(shown.size());
    float step = std::min(kCardW * 0.45f, n > 1 ? (maxWidth - kCardW) / (n - 1) : 0.0f);
    const float width = n > 0 ? kCardW + step * (n - 1) : kCardW;
    z.x = (kScreenW - width) / 2;
    z.y = 590;
    z.w = maxWidth;
    for (int i = 0; i < n; ++i) {
        SceneCard c;
        c.card = shown[static_cast<size_t>(i)];
        c.sel = isSelected(sel, kZoneHand, i);
        c.dim = playable && !playable(c.card);
        z.cards.push_back(c);
    }
    return z;
}

void addTable(Scene& sc, int viewer, int seats, const std::vector<int>& counts, const std::vector<std::string>& line2,
              const std::vector<int>& active) {
    const int view = viewer < 0 ? 0 : viewer;
    for (int s = 0; s < seats; ++s) {
        const SeatPlace sp = seatPlace(s, view, seats);
        SeatTag t;
        t.seat = s;
        t.line2 = s < static_cast<int>(line2.size()) ? line2[static_cast<size_t>(s)] : "";
        t.active = std::find(active.begin(), active.end(), s) != active.end();
        if (s == viewer) {
            t.x = kScreenW / 2;
            t.y = 560;
            sc.tags.push_back(t);
            continue;
        }
        const int n = s < static_cast<int>(counts.size()) ? counts[static_cast<size_t>(s)] : 0;
        Zone z;
        z.id = kZoneOpponent + s;
        z.lay = Lay::Fan;
        z.scale = 0.5f;
        z.w = 170;
        for (int i = 0; i < n; ++i) z.cards.push_back(SceneCard{kNoCard, false});
        const Rect r = zoneRect(z);
        z.x = sp.x - r.w / 2;
        z.y = sp.y - 10;
        sc.zones.push_back(z);
        t.x = sp.x;
        t.y = sp.y - 34;
        sc.tags.push_back(t);
    }
}

void addCentre(Scene& sc, int viewer, int seats, const std::vector<std::pair<int, Card>>& plays, int glowSeat) {
    const int view = viewer < 0 ? 0 : viewer;
    const float cx = kScreenW / 2, cy = 330;
    for (const auto& [seat, card] : plays) {
        const SeatPlace sp = seatPlace(seat, view, seats);
        // Towards the player: a short step from the centre in their direction.
        float dx = (sp.x - cx), dy = (sp.y - cy);
        const float len = std::max(1.0f, std::sqrt(dx * dx + dy * dy));
        dx = dx / len * 70;
        dy = dy / len * 60;
        Zone z;
        z.id = kZoneCentre + seat;
        z.lay = Lay::Pile;
        z.x = cx + dx - kCardW / 2;
        z.y = cy + dy - kCardH / 2;
        SceneCard c;
        c.card = card;
        c.glow = seat == glowSeat;
        z.cards.push_back(c);
        sc.zones.push_back(z);
    }
}

} // namespace ct
