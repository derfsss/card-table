# Casino

Source: the Anglo-American game as described on pagat.com
(<https://www.pagat.com/fishing/casino.html>), and Royal Casino from
<https://www.pagat.com/fishing/royal_casino.html> (the North American
rules). Card Table's own wording.

## Players and cards

2 to 4 players with a standard 52-card pack. Four play as two partnerships,
partners sitting opposite (or each for themselves, as an option).

Card values: Ace 1, 2 to 10 their face value. In Casino, Kings, Queens and
Jacks have no value; in Royal Casino, Jack 11, Queen 12, King 13, and an
Ace 1 or 14.

## Deal

The dealer (the last seat in the first deal, then passing to the left)
deals, in twos, four cards to each player and four face up to the table.
When everyone has played their four cards, the dealer gives each player
four more (none to the table), until the pack is used up: six rounds with
two players, four with three, three with four. The sidebar says which round
is the last.

## Play

Starting from the dealer's left, each player in turn plays one card from
their hand, to do one of these:

- **Capture.** A card takes table cards of the same value, and any sets of
  table cards that add up to its value, all at once (each table card in one
  set only): a 9 can take a 9, a 5 and 4, and a 6, 2 and Ace together. In
  Casino a court card takes just one table card of its rank. A build is
  taken whole, only by a card of its number.
- **Build.** Put the card on table cards to make a total that you hold
  another card for, to capture next turn:
  - a **single build**: cards adding up to the number (a 3 on a 5, to take
    with an 8);
  - a **multiple build**: two or more cards or sets each equal to the
    number (an 8 on an 8; or a 3 on a 5 together with a loose 6 and 2).
  - **Raising** a single build: add a card from your hand to make a higher
    number you hold a card for (a 2 on a build of 8, holding a 10). Table
    cards may join only as sets equal to the new number. A multiple build's
    number can't change, but you may add to it a card (or a card plus loose
    table cards) equal to its number.

  Builds can't be broken up. Anyone holding a card of a build's number may
  capture it. Whoever last added to a build **owns** it.
- **Trail.** Put the card face up on the table. You may trail even when you
  could capture, but **not while you own a build**.

A builder must always keep a card to capture each build they own, so a play
that would leave none is not allowed.

After the last card of the last round, the player who captured last takes
whatever is left on the table.

## Scoring

At the end of each deal, each side scores:

| | Points |
|---|---|
| Most cards (none if tied) | 3 |
| Most spades (none if tied) | 1 |
| Big Casino, the 10 of Diamonds | 2 |
| Little Casino, the 2 of Spades | 1 |
| Each Ace | 1 |
| Each sweep (option) | 1 |

That is 11 points a deal, plus sweeps. The first side to reach 21 wins; if
two reach it in the same deal, the higher score wins, and a tie means
another deal.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Game | **Casino**; Royal Casino | Royal Casino: court cards count 11, 12, 13 and can capture sums and be built with; an Ace counts 1 or 14 when capturing, so it takes builds and sets of 14 |
| Sweeps | **not scored**; 1 point each | A sweep is a capture that clears the table (the last cards taken at the end of the deal don't count, unless that capture itself clears the table) |
| Game length | **21 points**; 11 points; one deal | One deal: the higher score wins, and equal scores tie |
| Four players | **partners**; each for themselves | With two or three players, everyone plays for themselves |

## Departures from the source

- **One build of each number:** a build of a number already on the table
  must be added to the build that is there, not made separately.
- **Aces in Royal Casino** count 1 inside a build or a set, and 1 or 14
  when used to capture.
- **No building for partner:** pagat lists it only as a variation; the
  builder must hold the capturing card themselves.
- **Playing to 11:** pagat's 11-point game scores only the difference
  between the sides each deal. Card Table's 11-point option is simply the
  first to 11, scored as usual.
- **Scoring ties** with three players or sides: "most cards" and "most
  spades" go to the side with strictly the most; a tie at the top scores
  nothing.

## Playing in Card Table

- Click a card in your hand, then the table cards (or builds) you want to
  use, then press **Take**, **Build N** (one button for each number you can
  build), or **Trail** (which ignores any table cards picked).
- **Take** with no table cards picked takes as much as the card can.
- Each build shows its number and owner above it. The last card played to
  the table is highlighted.
- The sidebar shows the score and what each side has taken (cards, spades,
  and sweeps when they count).

## Computer players

- **Beginner** usually takes something when it can, otherwise plays any
  legal card.
- **Normal** weighs each play by the points at stake: Big and Little
  Casino, Aces, spades and cards captured, sweeps, builds it can take next
  turn, and trails that give the least away.
- **Expert** also looks at what the next opponent could capture after each
  play, over a few guesses at the hidden cards, and avoids setting them up.
