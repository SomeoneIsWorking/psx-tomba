// The memory card pages (Save from the field, Load from the title and the pause menu): 2D pictures of the retail
// buffer's width, so the presenter pillarboxes them.
#pragma once

class Core;

namespace tomba1 {

// DSPSUB2 holds the code slot 0x800E7388 over the area's overlays, so it is resident only while a card page runs:
// leaving the page reloads the area.
bool cardPageShown(Core &core);

} // namespace tomba1
