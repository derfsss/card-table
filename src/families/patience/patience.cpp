#include "families/patience/patience.hpp"

namespace ct::patience {

std::vector<int> Patience::waitingOn() const {
    if (done_) return {};
    return {0};
}

bool Patience::isLegal(const Action& a) const {
    if (done_ || a.seat != 0) return false;
    if (a.type == kGiveUp) return a.args.empty() && canGiveUp();
    return legal(a);
}

Action Patience::aiAction(int seat, int level, tabletop::Rng& rng) const {
    if (done_ || seat != 0) return {};
    return think(level, rng);
}

std::vector<Action> Patience::legalActions(int seat) const {
    std::vector<Action> v;
    if (done_ || seat != 0) return v;
    if (canGiveUp()) v.push_back({kGiveUp, 0, {}});
    for (const Action& a : moveList()) v.push_back(a);
    return v;
}

void Patience::doApply(const Action& a) {
    if (a.type == kGiveUp) {
        say("You give up.");
        finish(false);
        return;
    }
    ++moves_;
    play(a);
}

void Patience::finish(bool won) {
    done_ = true;
    won_ = won;
    say(resultText());
}

void Patience::addGiveUp(Scene& sc, const std::vector<Pick>& sel) const {
    if (!done_ && canGiveUp()) sc.buttons.push_back({kBtnGiveUp, givingUp(sel) ? "Really give up?" : "Give up", true});
}

bool Patience::pickGiveUp(std::vector<Pick>& sel, const Pick& p, PickResult& r) const {
    if (p.kind != Pick::ButtonPick || p.button != kBtnGiveUp || !canGiveUp()) return false;
    if (givingUp(sel)) {
        sel.clear();
        r.act = true;
        r.action = {kGiveUp, 0, {}};
    } else {
        sel = {p};
    }
    return true;
}

std::string Patience::standardPrompt(int viewer, const std::vector<Pick>& sel) const {
    if (done_) return resultText();
    if (viewer != 0) return "Watching.";
    if (givingUp(sel)) return "Click \"Really give up?\" to end this game, or anywhere else to carry on.";
    return "";
}

Action Patience::anyOf(const std::vector<Action>& v, tabletop::Rng& rng) {
    if (v.empty()) return {kGiveUp, 0, {}};
    return v[static_cast<size_t>(rng.below(static_cast<int>(v.size())))];
}

} // namespace ct::patience
