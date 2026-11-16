# Short villager tips

Paid villagers now give a short preparation tip based on the existing seeded
lookahead, rather than displaying the itinerary, day/phase, exact cost and long
projection disclaimer. For example:

> Rain may catch you at a Marshland stop ahead. Equip Boots to shorten that journey.

The internal target/path/forecast/quote and saved purchase remain unchanged.
Recommendations follow the implemented equipment rules: Boots for Rain on
Forest/Marshland; Lantern for Heavy Fog; Shepherd's Staff for Farm Fields/Hills/
Marshland otherwise. If the item is already equipped, the tip says to keep it
equipped. Where no applicable equipment benefit exists, it advises allowing extra
time. Weather is phrased as a possibility because route, timing and equipment
choices can change arrival conditions. No fake terrain, weather or item benefit
is introduced.

Free folklore lessons are also shortened to one or two brief sentences. Examples:

> Equipped Garlic stops Strigoi taking 1 Food at burial grounds in the Evening.

> Equip Pelin at crossroads in the Evening to stop Iele sending you back.

Garlic prevents the Strigoi penalty; it does not reduce the ordinary travel quote.
The free popup omits the repeated topic heading and free/no-extra-time boilerplate.
Paid offers, purchase receipts and decline messages are also shorter, while still
stating the Food price and two-hour leave cost. Paid cards say `Travel tip` and
journey history labels the stored message as `Travel advice`. Free lesson order,
stored paid-tip immutability and all existing costs/effects remain intact.

Inspected HEAD `c048bcc38e51b2cd24942a0f18f5d6601a4fb4e7`, branch
`playtest02/hotfix`. Pre-edit source/tools/status/patch are backed up in the chat
workspace at `artifacts/short-villager-tips-backup`. No commit/push.

Changed files under `RomanianPCG/Source/RomanianPCG/`:

- `BoardVillagerAdvice.cpp`: short target/equipment hint; projection unchanged.
- `BoardVillagerTutorial.cpp`: short authored free lessons; order unchanged.
- `BoardRumorWidget.cpp`: concise offer/free/reveal/decline messages.
- `BoardRunPresentation.cpp`: paid journal heading.
- `BoardNodeDebugPresentation.cpp`, `BoardNodeCardTests.cpp`: paid card label.
- `BoardVillagerAdviceTests.cpp`: new message contract and correct item conditions.

Also updated: `Tools/validate_villager_tutorials.py`, superseding notes in
`Docs/VILLAGER_TUTORIALS.md` and `Docs/PAID_VILLAGER_REPORTS.md`, this handoff and
`Docs/Evidence/ShortVillagerTips/*`.

Manual check: start a fresh run, visit free and paid villagers, and read their
short tips. Buying paid advice should name real terrain ahead and an applicable
item; free advice should teach a concise folklore rule. Old purchased messages
stay as originally recorded; new purchases use the short format. No maps, assets,
Config, travel rules, inventory restrictions, paid search or node floaters changed.

Commit remains pending approval.

Validation: two pre-edit native advice tests passed; UE 5.8 Development Editor
build passed; all 29 native run tests and 355 focused PIE interaction checks
passed. PIE read the actual widget text for all six short free lessons and nine
purchased tips, including identical replay, hidden/declined information and unchanged
Food/time transactions. No extra visual-layout change was needed: the existing
widget automatically fits the shorter text. Evidence is in Docs/Evidence/ShortVillagerTips/.

