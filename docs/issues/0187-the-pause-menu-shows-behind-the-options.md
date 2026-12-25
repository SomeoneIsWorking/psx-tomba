---
id: 0187
title: The pause menu shows faintly behind the Options and Abilities pages
status: resolved
created: 2026-12-25
---

# 0187: The pause menu shows faintly behind the Options and Abilities pages

Options opens the port's menu over the pause menu, its panel is see-through, and the pause menu kept drawing its frame and rows under it.

Fixed: `GameMenus::pauseDraw` draws nothing while the port's menu is open; the pause menu is back when it closes. Seen 2026-12-25 from the pause menu
through Options and World and back.
