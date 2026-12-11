# Gin Rummy

Source: Gin Rummy as described on pagat.com
(<https://www.pagat.com/rummy/ginrummy.html>), with the options below.
Card Table's own wording.

## Players and cards

Two players, a standard 52-card deck. Cards count: ace 1, 2 to 10 their
number, jack, queen and king 10 each.

## Aim

Arrange your hand into **melds** and keep the rest, your **deadwood**, as
low as you can:

- a **set** is 3 or 4 cards of the same rank (7♣ 7♦ 7♠);
- a **run** is 3 or more cards of one suit in sequence (4♥ 5♥ 6♥). The ace
  is low only: A-2-3 is a run, Q-K-A is not.

A card can belong to only one meld at a time. The deadwood count is the
total value of the cards not in melds.

## The deal

The first dealer is chosen at random. Each player gets 10 cards. The next
card is turned face up to start the discard pile; the rest is the stock.

**The first card:** the non-dealer may take the face-up card. If they pass,
the dealer may take it. If both pass, the non-dealer draws the top card of
the stock. Whoever takes a card then discards one, and play goes on in turn.

## A turn

1. **Draw** the top card of the stock or the top card of the discard pile.
2. **Discard** one card face up. A card just taken from the discard pile may
   not be thrown back on the same turn.

Instead of discarding normally you may **knock** if, after discarding,
your deadwood is **10 or less**: the hand ends. Knocking is never forced.
Knocking with no deadwood at all is **going Gin**.

**The stock runs out:** if only two cards are left in the stock and the
player who drew the last card before them discards without knocking, the
hand is a draw: nobody scores and the same dealer deals again.

## After a knock

The knocker's hand is laid out in melds (with the least deadwood) and
shown with its deadwood. The other player shows their hand and may then
**lay off** deadwood: add cards to the knocker's melds (the fourth card of
a set, or cards extending a run, one after another). There is no laying
off onto a Gin hand. The knocker never lays off.

## Scoring

The other player's deadwood (after laying off) is compared with the
knocker's:

- **Knocker lower:** the knocker scores the difference.
- **Undercut** (not Gin, and the other player's count is equal or lower):
  the other player scores the difference plus a **10** point bonus.
- **Gin:** the knocker scores **20** plus the other player's deadwood. Gin
  can't be undercut.

The winner of a hand deals the next one.

## End of the game

The first player to reach **100** points wins. As pagat describes, the
final account adds a **game bonus** of 100 (200 if the loser scored
nothing all game) and **20 for each hand won** (the "line" or "box"
bonus); these extras do not count towards reaching 100 and are shown on
the final summary. The winner is whoever reached 100.

## Options (chosen before the game)

Every option can be changed on the game's set-up screen, where each one has
a one-line explanation. **Reset to standard rules** puts them all back to
the defaults below.

| Option | Choices (default first) | Effect |
|---|---|---|
| Game | **Standard (knock with 10)**, Oklahoma Gin | Oklahoma: the first face-up card's value is the knock limit (ace 1: knock only with 1 or less; pictures 10); if it is a spade the hand scores double; game to 150 |
| Game length | **100 (Oklahoma 150)**, 50, 250 | The score that wins the game |
| Bonuses | **Gin 20, undercut 10, hands 20**; Gin 25, undercut 20, hands 20; Gin 25, undercut 25, hands 25 | The variations pagat lists |
| Big Gin | **off**, on | If all 11 cards form melds after drawing, you may lay them all down without discarding: 31 points plus the other player's deadwood |
| Next dealer | **winner of the hand**, loser of the hand, take turns | pagat's standard and its two variations |

## Departures from pagat.com

- **Melds are arranged for you.** When a player knocks, Card Table lays out
  the knocker's hand in the arrangement with the least deadwood (pagat lets
  the knocker choose). The other player's final deadwood is also counted
  in their best arrangement after laying off.
- **Big Gin** is not on pagat's page; it is a common house rule, off by
  default.
- **The knocker's discard** goes face up on the discard pile (pagat: face
  down); the hand is over by then, so it makes no difference.
- **Last two cards:** pagat mentions a variation in which the other player
  may take the last discard to knock; Card Table plays the standard rule
  (the hand is a draw).

## Playing in Card Table

- **Drawing:** click the stock or the discard pile. Before the first draw
  you are offered the face-up card first.
- **Discarding:** click a card, then press **Discard**, or **Knock** when
  your deadwood allows it. **Gin!** and **Big Gin!** appear when you have
  them.
- Cards in your best sets and runs have a green edge, and the card you just
  drew has a white edge until you discard. After a knock both hands
  are shown, arranged with the least deadwood. If you didn't knock, select
  cards that fit the knocker's sets or runs to lay them off, then press
  **Done**.

## Computer players

- **Beginner** takes a discard only to complete a meld and throws its
  highest loose card (sometimes a random one).
- **Normal** finds the arrangement with the least deadwood and discards to
  keep it low while keeping cards that could make melds.
- **Expert** also counts which cards it needs are still unseen, avoids
  feeding its opponent, and sometimes holds on for Gin.
