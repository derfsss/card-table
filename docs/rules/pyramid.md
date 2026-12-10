# Pyramid

Source: the game as described on Wikipedia
(<https://en.wikipedia.org/wiki/Pyramid_(solitaire)>), with the options
below; the number of passes in the option comes from BVS Solitaire's rules
page (<https://www.bvssolitaire.com/rules/pyramid.htm>). pagat.com has no
page of its own for Pyramid: its solitaire index links to BVS. Card Table's
own wording.

## Players and cards

One player, one standard 52-card deck. Cards count their number: Ace 1,
2 to 10 as marked, Jack 11, Queen 12, King 13.

## Deal

- **The pyramid:** 28 cards face up in seven rows, one card at the top and
  seven at the bottom. Each card is half overlapped by the two cards below
  it.
- **Stock:** the other 24 cards, face down.

## Play

- A pyramid card is **free** when no card overlaps it. At the start that is
  the bottom row.
- Take away any two free cards that **add up to 13**: a 6 and a 7, an Ace
  and a Queen, a 2 and a Jack. A **King** counts 13 and is taken away on its
  own.
- Turn cards from the stock one at a time. The turned card may be paired
  with a free pyramid card or with the top card of the waste. When you turn
  the next card, the last one, if still there, goes on top of the waste.
  The top card of the waste may be paired with any free card or with the
  turned card.
- There is one pass through the stock.

You win by pairing off **every card**: the pyramid, the stock and the waste.
The game ends when that is done or when no pair can be made and the stock
is used up.

## Scoring

Wikipedia scores the cards left in the pyramid: zero is perfect. Card Table
shows that count at the end.

## Options

| Option | Choices (default first) | Effect |
|---|---|---|
| Passes through the stock | **one**, three | Three: when the stock runs out, the waste may be turned over twice to go through it again (BVS's "two redeals"; Wikipedia's Par Pyramid) |
| The turned card | **pairs with the waste**, goes on the waste | The variant puts each turned card straight on the waste, so only the waste's top card is in play |
| Winning | **every card**, the pyramid | The relaxed game (Wikipedia's Relaxed Pyramid) is won as soon as the pyramid is cleared |

## Departures from the source

- Wikipedia doesn't say how many passes are allowed; Card Table plays one,
  with three as an option.
- A King must be clicked to be taken away; it isn't removed by itself.
- Wikipedia's other variants (Tut's Tomb, Apophis, Giza, Triangle, a
  reserve or a cell) and the combination rule are not offered.

## Playing in Card Table

- Click a free card, then the card it pairs with (the turned card and the
  waste's top card count as free). Click a King to take it away. Cards that
  can't be used now are greyed.
- Click the stock to turn a card; when it is empty and a pass is left,
  click its place to turn the waste over.
- **Undo** takes back moves; **Give up** (pressed twice) ends the game.
  **Info** shows the cards left and the passes.

## Computer players

In Card Table the computer plays patience only for "Suggest a move" and "Do
it for me" in the tutorial. It never sees the stock. Every level takes a
King away as soon as it can.

- **Beginner** makes any pair, and now and then turns the stock even when a
  pair is there.
- **Normal** makes the pair that takes the most pyramid cards and frees the
  most cards, especially high in the pyramid.
- **Expert** tries each pair it could make: it plays the game out to the
  end ten times the Normal way, with the stock shuffled differently each
  time, and makes the pair that did best on average.

Over 300 deals of the standard game: Beginner leaves 12.6 cards in the
pyramid on average, Normal 10.6 and Expert 9.7. With one pass even the
Expert clears the pyramid in only about one deal in 60.
