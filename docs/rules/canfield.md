# Canfield

Source: the game as described on Wikipedia
(<https://en.wikipedia.org/wiki/Canfield_(solitaire)>), with the options
below. pagat.com has no page of its own for Canfield. Card Table's own
wording. In Britain the game is often called Demon.

## Players and cards

One player, one standard 52-card deck.

## Deal

- **Reserve:** thirteen cards in a pile, face down, with the top one turned
  face up.
- **Foundations:** the next card is dealt face up as the first of four
  foundations. Its rank is the **base rank** for this deal: the other three
  foundations may be started only with a card of that rank.
- **Tableau:** four columns of one face-up card each.
- **Stock:** the other 34 cards, face down. Beside it is the **waste**.

## Aim

Build all 52 cards onto the foundations, one foundation per suit, each from
the base rank up through 13 cards.

## Play

- **Foundations** are built up in suit from the base rank, going round from
  the King to the Ace (with a base of 7: 7, 8 ... King, Ace, 2 ... 6).
- **Columns** are built down in alternating colours, also going round: a
  black King may go on a red Ace.
- From a column you may move its **top card**, or **the whole column** at
  once onto another column. Part of a column may not be moved.
- The top card of the **reserve** may be played to a foundation or a
  column; the card under it is then turned up.
- An **empty column** is filled at once with the top card of the reserve.
  When the reserve is used up, an empty column may be filled with the top
  card of the waste, whenever you choose.
- **The stock:** turn three cards at a time onto the waste; only the top
  card of the waste may be played. When the stock is empty, turn the waste
  over to make a new stock, as many times as you like.

The game ends when all 52 cards are on the foundations (won), or when you
give up.

## Scoring

**Casino** (the way Richard Canfield's casino ran it): you pay $52 for the
pack and win $5 for every card on the foundations at the end, the base card
included. A won game makes $208.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Cards turned from the stock | **three**, one | One at a time is much easier |
| Passes through the stock | **unlimited**, three, one | Canfield's casino limited the passes; most home play doesn't |
| Scoring | none, **casino** | Whether the casino score above is kept |

## Departures from the source

- **The reserve and the foundations:** Wikipedia says the top reserve card
  "must" be used whenever it can fill a gap or go to a foundation. Card
  Table fills gaps from the reserve by itself, but leaves playing a reserve
  card to a foundation to you.
- **Gaps once the reserve is gone** may be filled only from the waste, not
  by a card or column from the tableau (which would gain nothing).
- **Cards back from the foundations** are not allowed.
- **Casino stake:** sources give $50 or $52; Card Table uses $52, as its
  Klondike does: you need 11 cards on the foundations to come out ahead.
- **The end:** you click **Give up** when you are stuck; the game ends with
  the count of cards on the foundations.

## Playing in Card Table

- Click a card (the top of the waste, the reserve, or a column) to pick it
  up, then click where it goes. Clicking a column's bottom card picks up the
  whole column. Clicking the same card twice sends it to a foundation, or
  if it can't go there, to a column.
- Click the stock to turn cards; when it is empty, click it to turn the
  waste over (if passes remain).
- **Undo** takes back moves; **Give up** (pressed twice) ends the game.
  **Info** shows the base rank, the reserve, the passes and the score.

## Computer players

In Card Table the computer plays solitaire only for "Suggest a move" and
"Do it for me" in the tutorial, which use the Normal player. All of them
value getting cards out of the reserve above everything except the
foundations.

- **Beginner** makes a move that improves the position at once, often not
  the best one, and turns the stock when it sees none.
- **Normal** looks a few moves ahead (a few dozen positions) on the table
  and makes the first move towards the best position it finds.
- **Expert** tries each move it could make and looks ahead from each one
  (a few hundred positions in all). Once it has been through the stock it
  remembers the cards there and their order (as a person who watched them
  go by could), so it plans its turns of the stock too.

Turning three cards, Expert wins about a quarter of deals and Normal about
7%. None of them peeks: the reserve's face-down cards, and the stock until
it has been seen, are shuffled before they think.
