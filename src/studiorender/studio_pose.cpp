// Builds the draw's model-to-world skinning matrices from the prepared inverse binds, or takes them as they are
// when an array draw already supplies pose-to-world rows.
#include "studio_internal.h"

namespace studio
{
void BuildPose( const CPreparedModel &model, int lod, const matrix3x4_t *pBones, matrix3x4_t *pPose )
{
	if ( model.m_Flags & STUDIOHDR_FLAGS_STATIC_PROP )
	{
		pPose[0] = pBones[0];
		return;
	}

	const CStudioRange range = model.m_Lods[lod].m_PoseBones;
	for ( int i = range.m_First; i < range.m_First + range.m_Count; ++i )
	{
		const int bone = model.m_PoseBones[i];
		ConcatTransforms( pBones[bone], model.m_InverseBinds[bone], pPose[bone] );
	}
}

void BuildInstancePose( const CStudioPacket &draw, matrix3x4_t *pPose )
{
	const CPreparedModel &model = *draw.m_List.m_pModel;
	if ( !draw.m_PoseToWorld || ( model.m_Flags & STUDIOHDR_FLAGS_STATIC_PROP ) )
	{
		BuildPose( model, draw.m_List.m_Lod, draw.m_pBones, pPose );
		return;
	}

	const CStudioRange range = model.m_Lods[draw.m_List.m_Lod].m_PoseBones;
	for ( int i = range.m_First; i < range.m_First + range.m_Count; ++i )
	{
		const int bone = model.m_PoseBones[i];
		pPose[bone] = draw.m_pBones[bone];
	}
}

matrix3x4_t BoneToWorld( const CStudioPacket &draw, int bone )
{
	if ( !draw.m_PoseToWorld )
		return draw.m_pBones[bone];
	matrix3x4_t bind, boneToWorld;
	MatrixInvert( draw.m_List.m_pModel->m_InverseBinds[bone], bind );
	ConcatTransforms( draw.m_pBones[bone], bind, boneToWorld );
	return boneToWorld;
}
} // namespace studio
