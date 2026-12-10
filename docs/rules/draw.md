# Five-Card Draw

Source: Five-Card Draw as described on pagat.com
(<https://www.pagat.com/poker/variants/draw.html>), with the general poker
rules there (<https://www.pagat.com/poker/rules/>) for hand ranks, betting
and side pots, and the options below. Card Table's own wording.

## Players and cards

2 to 6 players, each for themselves, with a standard 52-card pack. Every
player starts with the same number of chips (1000 by default). Chips are
whole numbers.

Poker hands rank as in Texas Hold'em (see its rules page): straight flush,
four of a kind, full house, flush, straight, three of a kind, two pair, one
pair, high card. Aces are high, and also low in A-2-3-4-5. Suits never
break ties: equal hands share the pot.

## Deal

The deal moves one seat to the left each hand. Before the deal everyone
puts in an **ante** of 10 (or, as an option, the two players after the
dealer put in **blinds** of 20 and 40, as in Texas Hold'em). Each player is
dealt five cards face down, one at a time.

## Play

- **First round of betting:** the player to the dealer's left acts first
  (with blinds, the player left of the big blind). Each player in turn
  folds, checks (when nobody has bet), calls, or bets or raises.
- **The draw:** each player still in, starting from the dealer's left,
  throws away up to three cards (none: "standing pat") and is dealt as
  many new ones from the pack. If the pack runs out, the cards thrown away
  earlier are shuffled to make a new one.
- **Second round of betting:** from the first player still in to the
  dealer's left.
- **Showdown:** the players still in show their hands; the best hand wins.

If everyone but one folds, that player wins the pot at once.

By default the betting is **fixed limit**: every bet and raise is 40 before
the draw and 80 after it, and a round has at most a bet and three raises
(with blinds, the big blind counts as the bet). A player may always go all
in for less; an all-in raise smaller than a full one does not let players
who have already acted raise again.

**Side pots:** a player who is all in can win from each other player only
as much as they put in; the rest forms side pots for the players who put
in more. A tied pot is shared; an odd chip goes to the first winner to the
dealer's left.

### Jacks or better (an option)

With antes, the first bet before the draw may be made only by a player
holding a pair of Jacks or better ("openers"). Players without openers may
check, and may call or raise once someone has opened. If nobody opens, the
cards are thrown in, everyone antes again, and the cards are dealt again by
the same dealer; the pot stays for the new deal.

## End of the game

A player with no chips left is out. The game ends when one player has all
the chips, or after a set number of hands (an option). The most chips wins;
players who went out are placed by when they went out.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Stakes | **Fixed** (ante 10 or blinds 20 and 40, bets 40 and 80), double every 10 hands, double every 5 hands | Rising stakes |
| Game length | **Until one player has all the chips**, 20 hands, 50 hands, 100 hands | When the game ends |
| Starting chips | **1000**, 2000, 500 | Everyone's chips at the start |
| Betting | No limit, pot limit, **fixed limit** | No limit: a bet is at least 40 and a raise at least the last raise, up to all your chips. Pot limit: the same, but at most the pot, counting the call |
| Antes or blinds | **Antes**, blinds | How the pot is started |
| Opening | **Anything opens**, Jacks or better | Jacks or better (only with antes; with blinds anything opens) |
| Cards to draw | **Up to three**, four when keeping an Ace | Whether a player keeping only an Ace may change the other four |

## Departures from pagat.com

- **Openers** don't have to be shown, and a player who opened may throw
  away part of them ("split openers") freely.
- **Folding** is only offered when there is something to call.
- **Showing cards:** at the showdown every player still in shows their
  cards; the order is from the dealer's left.
- **After nobody opens** the same dealer deals again.

## Playing in Card Table

- **Your five cards** are at the bottom; the others' cards are small and
  face down round the table. The pack and the pot are in the middle.
- **Betting:** press **Fold**, **Check** or **Call**, or a bet button: in
  fixed limit **Bet** or **Raise to** the set amount; in pot and no limit
  **Bet** or **Min raise**, **Half pot**, **Pot** and (no limit) **All in**.
- **The draw:** click the cards you want to throw away (they rise), then
  press **Draw**; with nothing chosen the button says **Stand pat**.
- The **name plates** show each player's chips, their bet in this round,
  the dealer (D) and blinds, who has folded or is all in, and after the
  draw how many cards each drew ("drew 2", "pat"). The box at the top left
  shows the hand number, the stakes, the round, the pot and any side pots,
  and the last hand's result.

## Computer players

- **Beginner** plays its own cards: it calls with any pair, folds to big
  bets with nothing, raises now and then on a whim, and draws carelessly
  (it sometimes keeps a kicker with a pair, or draws to an inside
  straight).
- **Normal** draws as most players do (keeps pairs, two pair and better,
  four to a flush or an open-ended straight; otherwise its high cards),
  bets two pair or better, opens with Jacks or better, calls cheaply with
  small pairs and draws, and after the draw respects a player who stood
  pat or drew one.
- **Expert** works out its chance of winning by dealing out the cards it
  can't see about a hundred times at random, in whole numbers. Before the
  draw it plays out everyone's draw as Normal would; it reads the betting
  (an opener or raiser holds Jacks or better, a caller a pair or a draw).
  After the draw it uses the number of cards each player drew: one who
  stood pat holds a straight or better in its trials, one who drew one two
  pair or better, two three of a kind, three a pair. It
  compares its chance with the price of a call, sizes its bets by
  strength, slows down now and then, and bluffs now and then against one
  or two players.
