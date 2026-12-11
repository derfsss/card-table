# Canasta

Source: classic Canasta as described on pagat.com
(<https://www.pagat.com/rummy/canasta.html>), with its two-player game and
the options below. Card Table's own wording.

## Players and cards

Four players in two partnerships (partners sit opposite), the standard
game. Two or three players may also play, each for themselves (below).
Two 52-card packs and four jokers: 108 cards.

- **Wild cards:** the jokers and the twos.
- **Naturals:** aces, kings down to fours.
- **Red threes** are bonus cards; **black threes** are blocking cards.

**Card values:** joker 50; ace and two 20; king, queen, jack, 10, 9, 8 10
each; 7, 6, 5, 4 and black three 5 each.

## Aim

Partnerships score for the cards they meld and for bonuses. The game ends
when a side has **5000** or more after a hand; the higher score wins (if
the top scores tie, another hand is played).

## The deal

The dealer changes each hand, to the left. Each player gets 11 cards. The
next card is turned up to start the discard pile; if it is a wild card or a
red three, another is turned on top of it, and the pile is **frozen**. Any
red threes dealt are laid out face up by their holder and replaced from
the stock. The player left of the dealer starts.

## Melds

- A **meld** is 3 or more cards of the same rank, with **at least two
  naturals** and **at most three wild cards**. Wild cards cannot be melded
  on their own.
- A side has only one meld of each rank: more cards of that rank are added
  to it. You may add only to your own side's melds.
- A meld of **7 or more cards is a canasta**: **natural** (no wild cards,
  bonus 500) or **mixed** (bonus 300). Adding a wild card to a natural
  canasta makes it mixed.
- **Black threes** may be melded (3 or 4 of them, no wild cards) only when
  going out.
- **Red threes** are never kept in the hand: when you get one you lay it
  out at once and draw a replacement.

## The first meld

A side's first meld (one or more melds put down together) must be worth at
least a minimum count, depending on the side's score before the hand:

| Side's score | Minimum |
|---|---|
| below 0 | 15 |
| 0 to 1495 | 50 |
| 1500 to 2995 | 90 |
| 3000 or more | 120 |

Only the cards' values count (no bonuses). When taking the pile for the
first meld, only the top card and the cards from your hand count.
Exception: a player who melds their whole hand at once, including a
canasta, may go out without meeting the minimum.

## A turn

1. **Draw** the top card of the stock, or **take the whole discard pile**
   (below).
2. **Meld** if you wish: new melds, or cards added to your side's melds.
3. **Discard** one card on the pile. A wild card discarded **freezes** the
   pile; a black three on top stops the next player taking it.

## Taking the pile

You can never take the pile when its top card is a wild card or a black
three. Otherwise you must at once meld the top card, using cards from your
hand (never other cards from the pile), then take the rest of the pile into
your hand:

- **Frozen pile** (it contains a wild card or a red three turned at the
  start, or your side has not melded yet): only with **two natural cards**
  of the top card's rank from your hand.
- **Open pile:** with two naturals of its rank, or one natural and a wild
  card, or by adding the top card to your side's meld of that rank.

Taking the pile unfreezes it. A red three in the pile goes to your side's
red threes.

## Going out

You may go out (get rid of your last card, by melding or by discarding)
only once your side has a canasta. Until then you must keep at least one
card after discarding. Going out ends the hand. **Concealed:** if you go
out melding your whole hand in one turn, including a canasta of your own,
without having melded before and without adding to your partner's melds,
your side gets a bigger bonus.

**The stock runs out:** once it is empty, play goes on only while players
take the pile. A player must take it if it is open to their side and its
top card matches one of their side's melds. A player who would draw from
the empty stock ends the hand. If the last card of the stock is a red three,
it is laid out and the hand ends.

## Scoring

Each side adds:

- the value of all cards in its melds;
- 500 for each natural canasta, 300 for each mixed one;
- 100 for each red three (800 for all four), but **minus** that if the side
  has not melded at all;
- 100 for going out (200 if concealed);

and subtracts the value of all cards left in its players' hands.

## Two and three players

- **Two players:** 15 cards each; draw **two** cards from the stock (and
  discard one); a side needs **two canastas** to go out. If only one card is
  left in the stock, drawing it is a full draw.
- **Three players:** each for themselves: 13 cards each, draw two, one
  canasta to go out.

## Options (chosen before the game)

Every option can be changed on the game's set-up screen. **Reset to
standard rules** puts them all back to the defaults below.

| Option | Choices (default first) | Effect |
|---|---|---|
| Game length | **5000**, 2500, 10000 | The score that wins |
| Taking the pile | **a pair, a card and a wild, or your meld**; a pair, or your meld (not a canasta); always a natural pair | pagat's two restrictions on the open pile, and its "always frozen" variation |
| First meld | **by score: 15 / 50 / 90 / 120**, always 50 | The first-meld minimum |
| Going out | **one canasta (two for 2 players)**, two | Canastas a side needs to go out |

## Departures from pagat.com

- **Asking partner "may I go out?"** is not played: pagat allows going out
  without asking, so a player simply goes out or not.
- **Three players** play each for themselves. pagat's three-player game
  forms a temporary partnership of two against the first player to take the
  pile and plays to 7500; Card Table plays the simpler game to the usual
  target.
- **Pile-taking and the first meld** happen in one move: you select the
  cards that go with the top card (and any other melds needed to reach the
  first-meld minimum) and click the pile.
- **The pile's cards are public knowledge:** cards taken from the pile are
  treated as known by everyone (players could remember them), so computer
  players see which cards each player picked up.

## Playing in Card Table

- **Drawing:** click the stock. To take the pile, first select the hand cards
  you will meld with its top card, then click the pile.
- **Melding:** select cards, then press **Meld** (your first meld must reach
  the minimum shown in the sidebar). Click a meld of your side to add the
  selected cards to it.
- **Discarding:** click a card and press **Discard**, or drop a single
  selected card on the discard pile.
- Red threes are laid out and replaced for you, labelled "Red 3s" at the
  end of the side's meld row. A frozen pile has a gold edge; a finished
  canasta is shown as a squared pile of seven with a card of its rank on top,
  with a gold edge if it is natural.

## Computer players

- **Beginner** often misses chances to take the pile and discards at random.
- **Normal** builds its first meld from natural cards first, spends as few
  wild cards as it can, discards black threes and avoids ranks the next side
  has melded.
- **Expert** also keeps pairs for taking the pile and saves wild cards to
  finish canastas.
