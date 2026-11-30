#include "Items/DarkerItemTypes.h"

bool FDarkerItemInstance::CanStackWith(const FDarkerItemInstance& Other) const
{
    return ItemId == Other.ItemId && InscriptionTags == Other.InscriptionTags
        && Affixes == Other.Affixes && ReliquarySeed == Other.ReliquarySeed
        && ReliquaryTier == Other.ReliquaryTier && TableVersion == Other.TableVersion
        && UpgradeLevel == Other.UpgradeLevel && Infusion == Other.Infusion;
}
