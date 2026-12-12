#include "Aquila/Foundation/Serialization/BinaryReader.h"

namespace Aquila::Foundation {

bool BinaryReader::u8(Uint8 &out) {
	return bytes(&out, sizeof(out));
}

bool BinaryReader::u32(Uint32 &out) {
	return bytes(&out, sizeof(out));
}

bool BinaryReader::u64(Uint64 &out) {
	return bytes(&out, sizeof(out));
}

bool BinaryReader::f32(F32 &out) {
	return bytes(&out, sizeof(out));
}

bool BinaryReader::string(std::string &out) {
	Uint32 size = 0;
	if (!u32(size) || size > remaining()) {
		return false;
	}
	out.assign(reinterpret_cast<const char *>(m_data.data() + m_offset), size);
	m_offset += size;
	return true;
}

bool BinaryReader::bytes(void *out, Usize size) {
	if (size > remaining()) {
		return false;
	}
	std::memcpy(out, m_data.data() + m_offset, size);
	m_offset += size;
	return true;
}

}
