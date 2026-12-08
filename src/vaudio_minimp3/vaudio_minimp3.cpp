// IVAudio module that decodes MP3 streams with minimp3. It replaces the Miles stream decoder, so the engine's MP3
// mixer keeps its IAudioStream contract without RAD.

#include <stdint.h>
#include <string.h>

#include "tier1/interface.h"
#include "vaudio/ivaudio.h"

#define MINIMP3_IMPLEMENTATION
#include "minimp3/minimp3.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace
{

// MAX_FREE_FORMAT_FRAME_SIZE of minimp3: the largest frame it accepts, and so the number of buffered bytes that
// guarantees a whole frame is present.
const int kMaxFrameBytes = 2304;
const int kReadBufferSize = 8192;

class CMinimp3Stream : public IAudioStream
{
public:
	CMinimp3Stream( IAudioStreamEvent *pEventHandler );
	virtual ~CMinimp3Stream();

	virtual int Decode( void *pBuffer, unsigned int bufferSize );
	virtual int GetOutputBits();
	virtual int GetOutputRate();
	virtual int GetOutputChannels();
	virtual unsigned int GetPosition();
	virtual void SetPosition( unsigned int position );

	bool IsValid() const { return m_nRate != 0; }

private:
	bool DecodeFrame();
	bool FillReadBuffer();

	IAudioStreamEvent *m_pEventHandler;
	mp3dec_t m_Decoder;
	unsigned char m_ReadBuffer[kReadBufferSize];
	int m_nReadOffset;	// consumed bytes in m_ReadBuffer
	int m_nReadBytes;	// valid bytes in m_ReadBuffer
	int m_nStreamOffset;	// file offset of m_ReadBuffer[0]
	int m_nFrameStart;	// file offset of the frame the pending PCM comes from
	mp3d_sample_t m_Pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
	int m_nPcmBytes;
	int m_nPcmOffset;
	int m_nChannels;
	int m_nRate;
	bool m_bEndOfStream;
};

CMinimp3Stream::CMinimp3Stream( IAudioStreamEvent *pEventHandler )
{
	m_pEventHandler = pEventHandler;
	m_nReadOffset = 0;
	m_nReadBytes = 0;
	m_nStreamOffset = 0;
	m_nFrameStart = 0;
	m_nPcmBytes = 0;
	m_nPcmOffset = 0;
	m_nChannels = 0;
	m_nRate = 0;
	m_bEndOfStream = false;
	mp3dec_init( &m_Decoder );

	// The mixer reads the rate and the channel count before it asks for data, so decode the first frame here.
	DecodeFrame();
}

CMinimp3Stream::~CMinimp3Stream()
{
}

// Reads the next bytes of the stream through the event handler, refilling m_ReadBuffer from the front.
bool CMinimp3Stream::FillReadBuffer()
{
	if ( m_nReadOffset > 0 )
	{
		int nRemaining = m_nReadBytes - m_nReadOffset;
		if ( nRemaining > 0 )
		{
			memmove( m_ReadBuffer, m_ReadBuffer + m_nReadOffset, nRemaining );
		}
		m_nStreamOffset += m_nReadOffset;
		m_nReadBytes = nRemaining;
		m_nReadOffset = 0;
	}

	if ( m_nReadBytes >= kReadBufferSize )
	{
		return false;
	}

	int nRead = m_pEventHandler->StreamRequestData( m_ReadBuffer + m_nReadBytes,
		kReadBufferSize - m_nReadBytes, m_nStreamOffset + m_nReadBytes );
	if ( nRead <= 0 )
	{
		return false;
	}

	m_nReadBytes += nRead;
	return true;
}

// Decodes one frame into m_Pcm. Frames the handler cannot supply whole at the end of the stream are dropped.
bool CMinimp3Stream::DecodeFrame()
{
	for ( ;; )
	{
		while ( !m_bEndOfStream && m_nReadBytes - m_nReadOffset < kMaxFrameBytes )
		{
			if ( !FillReadBuffer() )
			{
				m_bEndOfStream = true;
			}
		}

		int nAvailable = m_nReadBytes - m_nReadOffset;
		if ( nAvailable <= 0 )
		{
			return false;
		}

		mp3dec_frame_info_t info = {};
		int nFrameStart = m_nStreamOffset + m_nReadOffset;
		int nSamples = mp3dec_decode_frame( &m_Decoder, m_ReadBuffer + m_nReadOffset, nAvailable, m_Pcm, &info );
		m_nReadOffset += info.frame_bytes;

		if ( nSamples > 0 )
		{
			m_nFrameStart = nFrameStart + info.frame_offset;
			m_nChannels = info.channels;
			m_nRate = info.hz;
			m_nPcmBytes = nSamples * info.channels * sizeof( mp3d_sample_t );
			m_nPcmOffset = 0;
			return true;
		}

		if ( m_bEndOfStream )
		{
			return false;
		}
	}
}

int CMinimp3Stream::Decode( void *pBuffer, unsigned int bufferSize )
{
	char *pOutput = (char *)pBuffer;
	unsigned int nWritten = 0;
	while ( nWritten < bufferSize )
	{
		if ( m_nPcmOffset >= m_nPcmBytes && !DecodeFrame() )
		{
			break;
		}

		unsigned int nAvailable = (unsigned int)( m_nPcmBytes - m_nPcmOffset );
		unsigned int nCopy = bufferSize - nWritten;
		if ( nAvailable < nCopy )
		{
			nCopy = nAvailable;
		}

		memcpy( pOutput + nWritten, (char *)m_Pcm + m_nPcmOffset, nCopy );
		m_nPcmOffset += (int)nCopy;
		nWritten += nCopy;
	}

	return (int)nWritten;
}

int CMinimp3Stream::GetOutputBits()
{
	return 16;
}

int CMinimp3Stream::GetOutputRate()
{
	return m_nRate;
}

int CMinimp3Stream::GetOutputChannels()
{
	return m_nChannels;
}

// The offset of the frame being played. Only the MP3 mixer's save and restore uses it, and it seeks to at most one
// frame before the saved time.
unsigned int CMinimp3Stream::GetPosition()
{
	return (unsigned int)m_nFrameStart;
}

void CMinimp3Stream::SetPosition( unsigned int position )
{
	mp3dec_init( &m_Decoder );
	m_nStreamOffset = (int)position;
	m_nReadOffset = 0;
	m_nReadBytes = 0;
	m_nFrameStart = (int)position;
	m_nPcmBytes = 0;
	m_nPcmOffset = 0;
	m_bEndOfStream = false;
}

class CVAudioMinimp3 : public IVAudio
{
public:
	virtual IAudioStream *CreateMP3StreamDecoder( IAudioStreamEvent *pEventHandler )
	{
		CMinimp3Stream *pStream = new CMinimp3Stream( pEventHandler );
		if ( !pStream->IsValid() )
		{
			delete pStream;
			return NULL;
		}

		return pStream;
	}

	virtual void DestroyMP3StreamDecoder( IAudioStream *pDecoder )
	{
		delete pDecoder;
	}

	// There is no Miles engine: the engine's music pinning holds a NULL handle and does nothing.
	virtual void *CreateMilesAudioEngine()
	{
		return NULL;
	}

	virtual void DestroyMilesAudioEngine( void * )
	{
	}
};

void *CreateVAudioMinimp3()
{
	return new CVAudioMinimp3;
}

}

EXPOSE_INTERFACE_FN( CreateVAudioMinimp3, IVAudio, VAUDIO_INTERFACE_VERSION );
