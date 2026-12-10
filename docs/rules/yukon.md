# Yukon

Source: the game as described on Wikipedia
(<https://en.wikipedia.org/wiki/Yukon_(solitaire)>), with the options
below. pagat.com has no page of its own for Yukon. Card Table's own
wording.

## Players and cards

One player, one standard 52-card deck. Aces are low (Ace, 2 ... King).

## Deal

Every card is dealt; there is no stock.

- **Tableau:** seven columns. The first column is a single card, face up.
  The other six get 6, 7, 8, 9, 10 and 11 cards: 1 to 6 cards face down,
  with five face-up cards on top of them.
- **Foundations:** four places at the right, empty at the start.

## Aim

Build all 52 cards onto the foundations: one foundation per suit, from the
Ace up to the King.

## Play

- **Columns** are built down in alternating colours: a red 7 on a black 8.
- **Any face-up card** may be moved, together with every card on top of it,
  whether or not those cards are in order. Only the card you pick up has
  to fit where it goes. This is what makes Yukon different from Klondike.
- An **empty column** may be filled only by a King (with any cards on it).
- When a face-down card is uncovered at the top of a column, it is turned
  face up.
- **Foundations** are built up in suit from the Ace, one card at a time,
  from the top of a column.

The game ends when all 52 cards are on the foundations (won), or when you
give up.

## Scoring

None: the game is won or lost, and the result says how many cards reached
the foundations.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Building on the columns | **alternate colours**, same suit | Same suit is Russian Solitaire: a 7 goes only on the 8 of its own suit. Much harder |
| Empty columns | **Kings only**, any card | Some versions let any card (with the cards on it) fill an empty column |

## Departures from the source

- **Turning up cards:** an uncovered face-down card is turned up
  automatically.
- **Foundations:** Wikipedia doesn't say whether a card may come back from a
  foundation. Card Table doesn't allow it.
- **The end:** you click **Give up** when you are stuck; the game ends with
  the count of cards on the foundations.

## Playing in Card Table

- Click any face-up card to pick it up (with the cards on it), then click
  where it goes. Clicking the same card twice sends it to a foundation if
  it can go.
- **Undo** takes back moves; **Give up** (pressed twice) ends the game.
  **Info** shows the rules in force and the face-down cards left.

## Computer players

In Card Table the computer plays solitaire only for "Suggest a move" and
"Do it for me" in the tutorial, which use the Normal player.

- **Beginner** makes a move that improves the position at once, often not
  the best one, and gives up when it sees none.
- **Normal** looks a few moves ahead (a few dozen positions) and makes the
  first move towards the best position it finds: cards up, face-down cards
  turned, cards in order, Aces and 2s not buried.
- **Expert** looks ten times as far (a few hundred positions). It wins
  about a quarter of deals, Normal about one in seven.

None of them peeks: the face-down cards are shuffled before they think,
so what they "see" under a card is only a guess.
