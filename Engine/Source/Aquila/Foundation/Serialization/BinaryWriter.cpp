#include "Aquila/Foundation/Serialization/BinaryWriter.h"

namespace Aquila::Foundation {

static_assert(std::endian::native == std::endian::little);

void BinaryWriter::u8(Uint8 value) {
	m_data.push_back(value);
}

void BinaryWriter::u32(Uint32 value) {
	bytes(&value, sizeof(value));
}

void BinaryWriter::u64(Uint64 value) {
	bytes(&value, sizeof(value));
}

void BinaryWriter::f32(F32 value) {
	bytes(&value, sizeof(value));
}

void BinaryWriter::string(std::string_view text) {
	u32(static_cast<Uint32>(text.size()));
	bytes(text.data(), text.size());
}

void BinaryWriter::bytes(const void *data, Usize size) {
	const auto *begin = static_cast<const Uint8 *>(data);
	m_data.insert(m_data.end(), begin, begin + size);
}

}
