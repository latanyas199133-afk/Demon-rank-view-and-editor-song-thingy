# Universal Level Rank

## What it does
Shows a compact label on a level information page:

`RANK: #<number>`

The mod builds the ranking data automatically from the Geometry Dash level-search server. It does not require users to enter level IDs.

## Global difficulty order
The numbering is continuous across these groups:

1. Demon
2. Insane
3. Harder
4. Hard
5. Normal
6. Easy

The size of each group is discovered from the server's rated-level search results. The next group starts immediately after the previous group's final rank; no example count is hardcoded.

## Within each difficulty
Geometry Dash does not publish an official universal rank ordering for all rated levels within the same difficulty. To avoid popularity-based sorting, this mod uses ascending level ID as a stable tie-break inside each group. The server's recent ordering is used only to page through results; it does not determine rank.

## Data collection and caching
- Searches rated levels only (`star=1`).
- Excludes Auto and unrated/N/A levels by requesting the six supported difficulty groups.
- Downloads pages in the background with a one-second pause between requests to avoid hammering the game server. The first complete scan can take a while because the official server returns only 10 levels per page.
- Caches completed ranking data in the mod's Geode save directory.
- Resumes an interrupted download from its saved progress.
- Refreshes the cache after seven days, while continuing to use the previous complete snapshot during the refresh.
- If no complete snapshot exists yet, the label shows `RANK: UPDATING`; it never invents a numeric rank. The previous complete snapshot remains usable while a weekly refresh is in progress.

## Source
Geometry Dash's `getGJLevels21.php` endpoint. The query uses recent search only as a pagination mechanism; results are sorted by level ID locally before ranks are assigned.

## Compatibility target
Geometry Dash 2.2081 on Android 64-bit with Geode 5.8.2.
