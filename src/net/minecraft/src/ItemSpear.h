#pragma once

#include "ItemSword.h"

// Modern Spear (Copper & Netherite):
// - Hold R2 (use): holds the spear extended forward like a lance (no bow charge);
//   enemies in front take continuous pierce damage scaled by your speed while rushing.
// - Tap R2: quick lunge impulse forward.
class ItemSpear : public ItemSword
{
public:
    ItemSpear(int id, EnumToolMaterial material);

    EnumAction getItemUseAction(ItemStack *itemstack) override;
    int getMaxItemUseDuration(ItemStack *itemstack) override;
    ItemStack *onItemRightClick(ItemStack *itemstack, World *world, EntityPlayer *entityplayer) override;
};
