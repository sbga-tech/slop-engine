// Filter the existing world decal and overlay lists before building meshes or running bind proxies.
#pragma once

class IMaterial;

enum class WorldDecalLayer
{
	All,
	Material,
	Forward,
};

bool DrawWorldDecalLayer( WorldDecalLayer layer, IMaterial *material, bool wireframe );
bool WorldDecalNeedsOrderedBlend( IMaterial *material );
