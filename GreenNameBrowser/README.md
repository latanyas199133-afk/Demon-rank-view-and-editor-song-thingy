# Green Name Level Browser

Android64 / Geometry Dash 2.2081 / Geode 5.8.2.

This first implementation milestone adds a main-menu entry and reads the official creator leaderboard. It identifies unregistered creators from the creator user objects (account ID key 16 is zero or absent) and displays their names and user IDs.

The next milestone is loading a selected creator's uploaded levels using `getGJLevels21.php` with `type=5` and that creator's user ID, then making the returned levels openable/playable.

Green usernames in Geometry Dash indicate unregistered users; they are not a special creator-rank color. The creator leaderboard is the discovery source used here.
