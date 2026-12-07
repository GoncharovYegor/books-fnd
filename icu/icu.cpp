#include "icu.h"

#include <cassert>
#include <format>
#include <mutex>
#include <stdexcept>

#include <unicode/translit.h>
#include <unicode/ucnv.h>
#include <unicode/unistr.h>
#include <unicode/ustring.h>

#include "fnd/NonCopyMovable.h"

#include "log.h"

bool ICU_Transliterate(const char* id, const std::u32string* src, std::u32string* dst)
{
	UErrorCode                                 status = U_ZERO_ERROR;
	const std::unique_ptr<icu::Transliterator> myTrans { icu::Transliterator::createInstance(id, UTRANS_FORWARD, status) };
	if (!myTrans)
	{
		*dst = *src;
		return false;
	}

	auto icuString = icu::UnicodeString::fromUTF32(reinterpret_cast<const int32_t*>(src->data()), -1);
	myTrans->transliterate(icuString);
	auto buf = std::make_unique_for_overwrite<int32_t[]>(icuString.length() * 4ULL);
	icuString.toUTF32(buf.get(), icuString.length() * 4, status);
	*dst = std::u32string { reinterpret_cast<char32_t*>(buf.get()) };

	return true;
}

using namespace HomeCompa::ICU;

namespace {

UConverter* CreateDecoder(const char* id, const bool setStopCallback)
{
	UErrorCode status  = U_ZERO_ERROR;
	auto*      decoder = ucnv_open(id, &status);
	if (U_FAILURE(status))
		throw std::runtime_error(std::format("cannot open {} decoder", id));

	if (setStopCallback)
		ucnv_setToUCallBack(decoder, UCNV_TO_U_CALLBACK_STOP, nullptr, nullptr, nullptr, &status);
	return decoder;
}

class Decoder final : public IDecoder
{
	NON_COPY_MOVABLE(Decoder)

public:
	Decoder(const char* id, const bool setStopCallback)
		: m_decoder { CreateDecoder(id, setStopCallback) }
	{
		PLOGV << id << " decoder created";
	}

	~Decoder() override
	{
		ucnv_close(m_decoder);
	}

private: // IDecoder
	std::string Decode(const std::string_view src) const override
	{
		const auto  uStr = DecodeImpl(src);
		std::string result;
		return uStr.toUTF8String(result);
	}

private:
	icu::UnicodeString DecodeImpl(const std::string_view src) const
	{
		std::lock_guard lock(m_guard);

		UErrorCode         status = U_ZERO_ERROR;
		icu::UnicodeString uStr(src.data(), static_cast<int32_t>(src.size()), m_decoder, status);
		if (U_FAILURE(status))
			throw std::runtime_error(std::format("cannot decode {}", src));

		return uStr;
	}

private:
	mutable std::mutex m_guard;
	UConverter*        m_decoder;
};

} // namespace

IDecoder::Ptr IDecoder::Create(const char* id, const bool setStopCallback)
{
	return std::make_unique<Decoder>(id, setStopCallback);
}
