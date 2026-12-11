# Whist

Source: classic (English short) Whist as described on pagat.com
(<https://www.pagat.com/whist/whist.html>), with the options below.
Card Table's own wording.

## Players and cards

4 players in two partnerships; partners sit opposite each other. A
standard 52-card deck; in each suit the cards rank A (high), K, Q, J, 10
down to 2. Play goes clockwise (to the left).

## Deal and trumps

The first dealer is chosen at random; the deal passes to the left after
each hand. The dealer deals all the cards one at a time, starting with the
player on their left, so everyone has 13.

The dealer's last card is turned face up: its suit is **trumps** for the
hand. It stays face up on the table until the dealer plays to the first
trick, when the dealer takes it back into their hand.

## Play

- The player on the dealer's left leads to the first trick; any card may
  be led.
- The others play in turn. You must follow the suit led if you can; if you
  can't, you may play any card, a trump or not.
- A trick is won by the highest trump in it, or if it has no trump, by the
  highest card of the suit led. The winner leads to the next trick.

## Scoring

When all 13 tricks have been played, the side that won more tricks scores
**1 point for each trick over six** (7 tricks: 1 point, 13 tricks: 7
points). The first side to reach **5 points** wins the game.

**Honours** (an option, off by default as many players leave them out): the
honours are the Ace, King, Queen and Jack of trumps. A side whose two hands
were dealt all four honours scores 4 points; three of them, 2 points. They
are scored after the tricks, so if the tricks win the game the honours are
not needed. A side that is one point short of game at the start of the
hand (4 points in a game of 5) may not score honours on that hand.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Game | **5**, 7, 10 | The points a side needs to win a game: 5 is classic English short whist, 7 the old American game, 10 long whist |
| Honours | **not counted**, counted | Whether honours score, as above |
| Match | **one game**, rubber | A rubber is won by the first side to win two games (scores go back to 0 after each game) |
| Trumps | **dealer's last card**, fixed rotation, rotation with a no-trump hand | Rotation: hearts, diamonds, spades, clubs in turn, with no card turned up; the last choice adds a hand with no trumps every fifth hand |

## Departures

- **Honours one short of game:** pagat says a side on 4 points (of 5) may
  not score honours. For games of 7 and 10 Card Table applies the same rule
  one point short of game (6 or 9 points).
- **Rubber:** pagat says only that a rubber is the best of three games.
  Card Table counts games won and nothing else (no rubber bonus points).
- **Revokes** can't happen: Card Table only lets you play a legal card.
- **Honours with no trumps:** in a no-trump hand there are no honours.

## Playing in Card Table

- **Playing:** click a card; cards you may not play are greyed out.
- The trump card turned up by the dealer is shown to the right of the trick,
  labelled as the dealer's, until the dealer plays it (in the dealer's own
  view it is dimmed: the card to play is the one in the hand). The name
  plates show each side's tricks this hand. Scores, games and honours are in
  the sidebar.

## Computer players

- **Beginner** plays by simple rules of thumb.
- **Normal** leads from strength, follows partner's lead, wins cheaply and
  trumps when it is void.
- **Expert** tries each card it could play against guesses at the hidden
  hands that respect the voids everyone has shown.
