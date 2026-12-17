#include "ItemSpear.h"
#include "EntityPlayer.h"
#include "ItemStack.h"
#include "World.h"
#include <cmath>

ItemSpear::ItemSpear(int id, EnumToolMaterial material)
    : ItemSword(id, material)
{
}

EnumAction ItemSpear::getItemUseAction(ItemStack *)
{
    // Held lance stance (not a bow charge)
    return EnumAction::block;
}

int ItemSpear::getMaxItemUseDuration(ItemStack *)
{
    return 72000;
}

ItemStack *ItemSpear::onItemRightClick(ItemStack *itemstack, World *world, EntityPlayer *player)
{
    if (player != nullptr && itemstack != nullptr)
    {
        // Enter continuous held-spear stance (piercing is handled every few ticks
        // while held in ModernCombatMod for both Player 1 and Player 2).
        player->setItemInUse(itemstack, getMaxItemUseDuration(itemstack));

        // Initial small forward lunge impulse if moving or on ground
        const float yawRad = player->rotationYaw * 0.0174532925f;
        player->motionX += -std::sin(yawRad) * 0.35f;
        player->motionZ +=  std::cos(yawRad) * 0.35f;
        if (world != nullptr)
            world->playSoundAtEntity(player, "random.bow", 0.5f, 1.3f);
    }
    return itemstack;
}
