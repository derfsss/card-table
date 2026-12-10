# Omaha

Source: pot-limit Omaha (high only) as described on pagat.com
(<https://www.pagat.com/poker/variants/omaha.html>), with the general
poker rules there (<https://www.pagat.com/poker/rules/>) for hand ranks,
betting and side pots, and the options below. Card Table's own wording.

## Players and cards

2 to 8 players, each for themselves, with a standard 52-card pack. Every
player starts with the same number of chips (1000 by default). Chips are
whole numbers.

Poker hands rank as in Texas Hold'em (see its rules page): straight flush,
four of a kind, full house, flush, straight, three of a kind, two pair, one
pair, high card. Aces are high, and also low in A-2-3-4-5. Suits never
break ties: equal hands share the pot.

## Deal

The **dealer button** moves one seat to the left each hand. The player to
its left puts in the **small blind** (10) and the next player the **big
blind** (20). With two players the dealer puts in the small blind.

Each player is dealt **four** cards face down, the **hole cards**. Five
shared cards are dealt face up in the middle later: three at once (the
**flop**), then one (the **turn**), then one more (the **river**).

## Play

As in Texas Hold'em there are four rounds of betting: after the hole cards,
after the flop, after the turn and after the river. Before the flop the
player left of the big blind acts first (with two players, the dealer);
after it, the first player still in to the dealer's left. On your turn you
may fold, check (when nobody has bet), call, or bet or raise.

By default the betting is **pot limit**: a bet is at least the big blind
and a raise at least as big as the last bet or raise in this round, and
neither may be more than the pot: you may raise by at most the whole pot
after first counting your call. A player may always go all in for less.
An all-in raise smaller than a full raise does not let players who have
already acted raise again.

## Showdown

After the last round the players still in show their cards. Each hand is
made of **exactly two** of the player's four hole cards and **exactly
three** of the five shared cards. So four Hearts on the board give you a
flush only if two of your own cards are Hearts, and four cards in a row
on the board make you a straight only if two of yours fit it.

The best hand wins the pot. **Side pots:** a player who is all in can win
from each other player only as much as they put in; the rest forms side
pots for the players who put in more. A tied pot is shared; an odd chip
goes to the first winner to the dealer's left.

## End of the game

A player with no chips left is out. The game ends when one player has all
the chips, or after a set number of hands (an option). The most chips wins;
players who went out are placed by when they went out.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Blinds | **Fixed** (10 and 20), double every 10 hands, double every 5 hands | Rising blinds |
| Game length | **Until one player has all the chips**, 20 hands, 50 hands, 100 hands | When the game ends |
| Starting chips | **1000**, 2000, 500 | Everyone's chips at the start |
| Betting | No limit, **pot limit**, fixed limit | No limit: any amount up to all your chips. Fixed limit: every bet and raise is 20 before the flop and on it, 40 on the turn and the river, and a round has at most a bet and three raises (the big blind counts as the bet before the flop) |

## Departures from pagat.com

- **High only:** the Hi-Lo game (Omaha Eight or Better) is not offered.
- **Folding** is only offered when there is something to call.
- **Showing cards:** at the showdown every player still in shows their
  cards.
- **Bets** are made with buttons (see below), not any amount at all.
- **Dead button and missed blinds:** when a player goes out, the button
  simply moves to the next player who still has chips.

## Playing in Card Table

- **Your four hole cards** are at the bottom; the shared cards are in the
  middle, with the pot above them. The others' cards are small and face
  down round the table.
- **On your turn** press **Fold**, **Check** or **Call**, or a bet button:
  **Bet** or **Min raise** (the smallest allowed), **Half pot** and **Pot**
  (the largest allowed in pot limit). In no limit there is also **All in**;
  in fixed limit a single **Bet** or **Raise** button. Each button shows the
  total your bet will come to.
- The **name plates** show each player's chips, their bet in this round,
  the dealer (D) and the blinds (SB, BB), and who has folded or is all in.
- The box at the top left shows the hand number, the blinds, the betting,
  the pot and any side pots, and the last hand's result. At the end of
  each hand a summary shows the cards and who won what.

## Computer players

- **Beginner** plays its own cards: it likes most starting hands, calls
  with any pair it makes, folds to big bets with nothing, and raises now
  and then on a whim.
- **Normal** scores its four starting cards (high pairs, cards of one
  suit, cards in sequence, high cards; three of a kind in the hand counts
  against), then judges its made hand against the board (a flush or
  straight is worth less when the board is paired, two pair is worth
  little against several players) and its flush and straight draws against
  the price of a call.
- **Expert** works out its chance of winning by dealing out the unknown
  cards about a hundred times at random (in whole numbers). It reads the
  betting: a player who raised before the flop is dealt only good starting
  hands in these trials, one who called only fair ones, and one who bet
  after the flop cards that pair the board or each other. It compares its
  chance with the price of a call, sizes its bets by strength, slows down
  now and then, and bluffs now and then against one or two players.
