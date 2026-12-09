# Klondike

Source: the game as described on Wikipedia
(<https://en.wikipedia.org/wiki/Klondike_(solitaire)>), with the options
below. pagat.com has no page of its own for Klondike: its patience index
links to other sites. Card Table's own wording.

## Cards and layout

One player, one standard 52-card deck. Aces are low (Ace, 2 ... King).

- **Tableau:** seven columns, dealt left to right. The first column has one
  card, the second two, and so on to seven. Only the top card of each
  column is face up.
- **Stock:** the other 24 cards, face down, at the top left. Beside it is
  the **waste**, where cards turned from the stock go face up.
- **Foundations:** four places at the top right, empty at the start.

## Aim

Build all 52 cards onto the foundations: one foundation per suit, from the
Ace up to the King.

## Play

- **Foundations** are built up in suit: an Ace starts one, then the 2 of
  the same suit, and so on.
- **Columns** are built down in alternating colours: a red 7 on a black 8.
- Any face-up card in a column may be moved, together with all the cards
  on top of it, onto another column (if its top card is the right one).
- An **empty column** may be filled only by a King (with any cards on it).
- When a face-down card is uncovered at the top of a column, it is turned
  face up.
- The top card of the waste may be played to a foundation or a column.
- **The stock:** turn cards from the stock onto the waste. When the stock is
  empty, the waste may be turned over to make a new stock, if the passes
  allowed (below) are not used up.
- A card on a foundation may be moved back down onto a column.

The game ends when all 52 cards are on the foundations (won), or when you
give up because no useful move is left.

## Scoring

**Standard** (Windows Solitaire):

| Move | Points |
|---|---|
| Waste to column | +5 |
| Waste to foundation | +10 |
| Column to foundation | +10 |
| Turning up a face-down column card | +5 |
| Foundation to column | -15 |
| Turning the waste over (one card at a time) | -100 |
| Turning the waste over (three cards at a time) | -20 |

The score never goes below 0.

**Vegas:** you pay $52 to play and win $5 for every card on the
foundations, so the score is -$52 plus $5 a card.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Cards turned from the stock | **one**, three | How many cards each click on the stock turns over; with three, only the top one of them may be played |
| Passes through the stock | **unlimited**, three, one | How many times you may go through the stock |
| Scoring | none, **standard**, Vegas | Which score is kept (above) |
| Cards back from the foundations | **allowed**, not allowed | Whether a foundation card may be moved back onto a column |

## Departures

Wikipedia lists five ways of dealing the stock and calls none of them
standard. Card Table's choices:

- **Default deal:** one card at a time with unlimited passes, as most
  computer versions play it. Wikipedia's other ways are all options:
  three at a time with unlimited passes or three passes, and one at a time
  with three passes or a single pass (Las Vegas).
- **Turning up cards:** an uncovered face-down card is turned up
  automatically.
- **Standard scoring:** Wikipedia gives -100 only for turning the waste over
  when playing one card at a time. Card Table also takes off 20 per turn
  when playing three at a time, as Windows does. No time bonus or time
  penalty (Card Table keeps no clock).
- **Vegas scoring:** Wikipedia gives an example (pay $50, win $5 a card).
  Card Table uses the common $52 stake, so that a won game makes $208.
  Each game is scored on its own: there is no running total across games.
- **The end:** Wikipedia says the game is lost when no "meaningful moves"
  are left. Card Table doesn't decide this for you: you click **Give up**,
  which ends the game with the count of cards on the foundations.

## Playing in Card Table

- Click a card to pick it up (with the cards on it), then click where it
  goes. Clicking the same card twice sends it to a foundation if it can go.
- Click the stock to turn cards; when it is empty, click it to turn the
  waste over (if passes remain).
- **Undo** takes back moves; **Give up** (pressed twice) ends the game.
  **Info** shows the score and passes.

## Computer players

In Card Table the computer plays solitaire only for "Suggest a move" and
"Do it for me" in the tutorial. It plays to the foundations first, then
moves that turn up a face-down card, then cards from the waste, and turns
the stock when nothing else helps. It wins about 40% of deals drawing one
card and 12% drawing three.
