# Cutscenes

`[cup_final]` in `4cc.ini` lets an exhibition match play the cutscenes of other competitions. Set
`enabled=1`, and General Settings before a match has two more rows, **Cutscenes : Entrance** and
**Cutscenes : Full Time**. Normal, the first choice in both, leaves the match as it is.

- A rematch skips the entrance, so start a new match to see it.
- A crowd choreography shows only in a stadium with stands.
- The full time scenes play only when a team wins, in normal time, extra time or a shootout.
- The code beside each choice is the one that `4cc.log` and the
  [cutscene tables](tools.md#change-cutscenes) use.

## Entrance

A final with a trophy shows it on a plinth before the teams walk out.

| Choice | Code | What it shows |
|---|---|---|
| Champions League : Final | 10018 | its trophy |
| Champions League | 10014 | a match before the final |
| Champions League : Choreography | 10015 | the same, with a crowd choreography |
| Europa League : Final | 10019 | its trophy |
| Europa League | 10016 | a match before the final |
| Europa League : Choreography | 10017 | the same, with a crowd choreography |
| Super Cup | 1001a | its trophy |
| Copa Libertadores : Final | 10028 | its trophy |
| Copa Libertadores | 10027 | a match before the final, with smoke and fireworks |
| Copa Sudamericana : Final | 10028 | its trophy |
| Copa Sudamericana | 10027 | a match before the final, with smoke and fireworks |
| Recopa Sudamericana | 10028 | its trophy |
| AFC Champions League : Final | 10032 | its trophy |
| AFC Champions League | 10030 | a match before the final |
| AFC Champions League : Choreography | 10031 | the same, with a crowd choreography |
| Club World Cup : Final | 1002f | its trophy |
| Club World Cup | 10007 | a match before the final |
| International, European, Asian, African and American Cup : Final | 1002c | its trophy, then both teams line up for the anthems |
| International Cup : Final, Home Anthem | 1002a | only the home team's anthem |
| International Cup : Final, Away Anthem | 1002b | only the away team's anthem |
| International Cup : Final, No Anthem | 10029 | a short line-up |
| International, European, Asian, African and American Cup | 10004 | a match before the final, with both anthems |
| KONAMI Cup : Final | 1002f | its trophy |
| National Team v Club : Final | 1002d | the KONAMI Cup's trophy |
| Club v National Team : Final | 1002e | the KONAMI Cup's trophy |
| Domestic Cup : Final | 10012 | no trophy |
| Domestic Cup : Final, Anthem | 10013 | no trophy, both teams line up |
| S. American Cup : Final | 10025 | no trophy, with smoke |
| S. American Cup : Final, Anthem | 10026 | no trophy, with smoke, both teams line up |
| Derby | 10007 | a long entrance |
| S. American Derby | 1001b | a long entrance, with smoke and fireworks |
| League : Choreography | 10008 | a long entrance, with a crowd choreography |
| League : Featured Player | 10009 | one player in close-up |
| League : Home 1 to 4 | 1000a to 1000d | short entrances for a home match |
| League : Away 1 to 4 | 1000e to 10011 | short entrances for an away match |
| S. American League : Featured Player | 1001c | one player in close-up, with smoke |
| S. American League : Home 1 to 4 | 1001d to 10020 | short entrances for a home match |
| S. American League : Away 1 to 4 | 10021 to 10024 | short entrances for an away match |

## Full Time

| Choice | Code | What it shows |
|---|---|---|
| Champions League | 70011 | the trophy being engraved, then lifted |
| Europa League | 70013 | its trophy |
| Super Cup | 70015 | its trophy |
| Copa Libertadores | 70017 | its trophy |
| Copa Sudamericana, Recopa | 70017 | a trophy KONAMI made up; the game has no other for these two |
| AFC Champions League | 70019 | its trophy |
| Club World Cup | 7000d | its trophy |
| International Cup | 70003 | its trophy |
| European Cup | 7000b | its trophy |
| Asian Cup | 70009 | its trophy |
| African Cup | 70005 | its trophy |
| American Cup | 70007 | its trophy |
| KONAMI Cup | 7000f | its trophy, in the team photo |
| Cup Win, No Trophy | 70001 | celebrations and a team photo |
| League Title | 7001b | celebrations in front of the fans and a team photo |
| League Title : Second Division | 70022 | a smaller celebration and a team photo |
| League Title : S. America | 7001f | celebrations in front of the fans and a team photo |
| League Title : France | 7001c | the league's plate |
| League Title : France, Second Division | 7001d | its trophy |
| League Title : Netherlands | 7001e | the league's plate |
| League Title : Brazil | 70020 | its trophy, on a stage |
| League Title : Chile | 70021 | its trophy, on a stage |
| Runner-up | 70025 | the losing team, downcast |
| Third Place | 70027 | the winners greet the other team and the fans |
| Promotion | 70029 | the winners celebrate |
| Relegation | 7002a | the losing team, downcast |
| Last League Match | 7002b | the winners greet the other team and the fans |
| Retirement | 7002d | a player of the winning team says goodbye to the fans |
| Retirement : Legend | 7002c | the same, with an extra lap of the pitch |

In Master League and Become a Legend these last two show the player who really retires. In an exhibition
match nobody does, so the game picks one of the winning team's eleven starters at random.
