# Scorpion

Source: the game as described on Wikipedia
(<https://en.wikipedia.org/wiki/Scorpion_(solitaire)>), with the options
below. pagat.com has no page of its own for Scorpion. Card Table's own
wording.

## Players and cards

One player, one standard 52-card deck. Aces are low (Ace, 2 ... King).

## Deal

- **Tableau:** seven columns of seven cards (49 cards). In each of the first
  four columns the bottom three cards are face down and the other four face
  up; the last three columns are all face up.
- **Spare cards:** the last three cards are put aside face down.

## Aim

Build the four suits, each in one column, from the King at the bottom down
to the Ace on top. There are no foundations: the finished suits stay in
their columns.

## Play

- A card goes on the **next card up of its own suit**: the 6 of Spades on
  the 7 of Spades. Nothing goes on an Ace.
- **Any face-up card** may be moved, together with every card on top of it,
  whether or not those cards are in order. Only the card you pick up has to
  fit.
- An **empty column** may be filled only by a King (with any cards on it).
- When a face-down card is uncovered at the top of a column, it is turned
  face up.
- **The spare cards:** once in the game you may deal them, face up, one on
  each of the first three columns.

The game is won when all four suits are built, King to Ace, in four of the
columns; otherwise it ends when you give up.

## Scoring

None: the game is won or lost, and the result says how many suits were
finished.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Face-down cards | **first four columns**, first three (Scorpion II) | Scorpion II hides three cards in each of the first three columns only, which is easier |
| Empty columns | **Kings only**, any card | Any card (with the cards on it) in an empty column is the variant Wasp, also easier |
| The three spare cards | **face down**, face up | Face up, you can see what the spare cards are before you deal them (as in Three Blind Mice) |

## Departures from the source

- **Empty columns:** Wikipedia allows a King, or a run in suit headed by a
  King. Card Table lets a King move there with whatever cards are on it,
  as any other face-up card moves.
- **When to deal the spare cards:** Wikipedia says they are dealt "when no
  more moves are possible". Card Table lets you deal them whenever you
  like, as most computer versions do; it is your choice.
- **The end:** you click **Give up** when you are stuck; the game ends with
  the count of finished suits.

## Playing in Card Table

- Click any face-up card to pick it up (with the cards on it), then click
  the column where it goes. Clicking the same card twice moves it onto the
  next card of its suit if it can, or else into an empty column.
- Click the spare cards (top left) to deal them.
- **Undo** takes back moves; **Give up** (pressed twice) ends the game.
  **Info** shows the spare cards, the rule for empty columns and the
  face-down cards left.

## Computer players

In Card Table the computer plays solitaire only for "Suggest a move" and
"Do it for me" in the tutorial, which use the Normal player. All of them
value runs in suit standing on a King at the bottom of a column, since
those never need to move again.

- **Beginner** makes a move that improves the position at once, often not
  the best one, and deals the spare cards when it sees none.
- **Normal** looks a few moves ahead (a few dozen positions) and makes the
  first move towards the best position it finds.
- **Expert** looks ten times as far; with the spare cards on show, its look
  ahead includes dealing them.

Normal and Expert each win about one deal in ten: in Scorpion looking
further ahead helps them little. None of them peeks: the face-down cards (and the spare cards, unless they
are on show) are shuffled before they think.
