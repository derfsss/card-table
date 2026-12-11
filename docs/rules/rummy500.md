# Rummy 500

Source: 500 Rum as described on pagat.com
(<https://www.pagat.com/rummy/500rum.html>), with the options below.
Card Table's own wording.

## Players and cards

2 to 6 players, each for themselves. Up to 4 players use one 52-card deck
and 2 jokers; 5 or 6 players use two decks and 4 jokers (108 cards).

**Card values:** 2 to 10 their number; jack, queen, king 10; ace 15, but
an ace melded low in a run (A-2-3...) counts 1; joker 15.

## Aim

Score points by laying cards on the table in melds. The game ends when a
player has **500** or more after a hand; the highest score wins. If the
highest score is tied, another hand is played.

## Melds

- A **set**: 3 or 4 cards of the same rank. With two decks, all different
  suits.
- A **run**: 3 or more cards of one suit in sequence. The ace is either low
  (A-2-3) or high (Q-K-A), never both at once (no K-A-2).
- **Jokers** are wild. Each joker stands for one stated card (in a run, a
  stated place) that never changes. A meld needs at least one real card.
- **Laying off:** you may add cards to any meld on the table, yours or
  another player's (a fourth card to a set, or more cards at either end of
  a run). The points for a card go to the player who put it down.

## The deal

The dealer changes each hand, to the left. With 2 players each gets 13
cards; with 3 or more, 7 each. The next card starts the discard pile; the
rest is the stock. The player left of the dealer starts.

## A turn

1. **Draw**: take the top card of the stock, or take cards from the
   discard pile. The discard pile is spread out so that every card shows.
   You may take the top card, or any card lower down, but then:
   - you take every card above it too; and
   - you must at once use the **deepest card you took** in a meld: a new
     meld (with cards from your hand or the other cards you took) or a lay
     off on the table.
2. **Meld**: lay down as many sets and runs and lay off as many cards as
   you like.
3. **Discard** one card face up on the pile. If you took only the top card
   of the pile, you may not discard that same card.

## End of a hand

The hand ends when a player has no cards left: they may meld or lay off
all their cards, or meld all but one and discard it. It also ends when a
player whose turn it is would draw from an empty stock: once the stock is
empty you may still take from the pile; otherwise the hand ends.

## Scoring

Each player scores the value of every card they put on the table this hand
(their melds and their lay-offs), minus the value of every card still in
their hand. Hand scores and totals may be negative.

## Options (chosen before the game)

Every option can be changed on the game's set-up screen. **Reset to
standard rules** puts them all back to the defaults below.

| Option | Choices (default first) | Effect |
|---|---|---|
| Game length | **500**, 250, 1000 | The score that wins |
| Aces in runs | **high or low**, low only | Whether Q-K-A is allowed as well as A-2-3 |
| Taking a buried card | **meld it or lay it off**, start a new meld with it | pagat's variation: the deepest card taken must start a new meld of three or more |
| Going out | **any way**, must discard last | pagat's variation: you may not meld your last card |
| Jokers | **on**, off | pagat's original form of the game has no jokers |
| Card values | **face value, aces 15**; 5 / 10 / 15 | pagat's variation: 2-9 are 5, 10 and pictures 10, aces and jokers 15 (a low ace 5) |

## Departures from pagat.com

- **Calling "Rummy!"** (taking a playable discard out of turn) is not
  played. pagat lists games without it as a variation.
- **The target:** pagat's page says both "500 or more" and "exceed 500";
  Card Table ends the game at 500 or more.
- **Jokers' places** are chosen for you when you meld from the screen: a
  joker fills a gap in a run, or else extends it upwards, then downwards;
  with a single real card and jokers, a set is chosen first. (Computer
  players and saves may state any valid place.)
- **A taken top card as your last card:** if the card you just took from
  the top of the pile is the only card you have left, you may discard it.

## Playing in Card Table

- **Drawing:** click the stock, or a card in the spread discard pile. To take
  a buried card, first select the hand cards you will meld it with, then
  click it; the meld is made at once.
- **Melding:** select cards, then press **Meld**. To lay off, select cards
  and click a meld on the table.
- **Discarding:** click a card and press **Discard**, or drop a single
  selected card on the discard pile.
- Each card on the table counts for the player who laid it down. The names
  over a meld say who laid its cards (and what a joker in a run stands
  for); your own cards there have a gold edge.

## Computer players

- **Beginner** looks only at the top discard and plays simply.
- **Normal** values its hand as meldable points less deadwood, and considers
  every card in the pile it could legally use.
- **Expert** also values near-melds, is careful about big pickups when
  someone is about to go out, and avoids feeding the next player.
