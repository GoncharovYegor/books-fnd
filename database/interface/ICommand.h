#pragma once

#include <format>
#include <stdexcept>

#include <QString>

namespace HomeCompa::DB {

class ICommand;
template <typename T>
int BindImpl(ICommand& command, size_t index, T value) = delete;
template <typename T>
int BindImpl(ICommand& command, std::string_view name, T value) = delete;

template <typename T>
concept IsString = std::is_same_v<T, const std::string&> || std::is_same_v<T, std::string> || std::is_same_v<T, const char*> || std::is_same_v<T, QStringView> || std::is_same_v<T, QString>;

template <typename T>
concept IsEnum = std::is_enum_v<T>;

template <typename T>
struct is_optional : std::false_type
{
};

template <typename T>
struct is_optional<std::optional<T>> : std::true_type
{
};

template <typename T>
concept IsOptional = is_optional<T>::value;
template <typename T>
concept NotString = !IsString<T> && !IsOptional<T> && !IsEnum<T>;

class ICommand // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	class BindStream
	{
	public:
		BindStream(ICommand& cmd, const size_t idx)
			: m_cmd { cmd }
			, m_idx { idx }
		{
		}

		template <typename T>
		BindStream& operator<<(T value)
		{
			auto rc = m_cmd.Bind(m_idx, value);
			if (rc != 0)
				throw std::runtime_error(std::format("cannot bind with index {}", m_idx));

			++m_idx;
			return *this;
		}

	private:
		ICommand& m_cmd;
		size_t    m_idx;
	};

public:
	virtual ~ICommand() = default;

public:
	virtual bool Execute() = 0;

	virtual int Bind(size_t index)                               = 0;
	virtual int BindInt(size_t index, int value)                 = 0;
	virtual int BindLong(size_t index, long long int value)      = 0;
	virtual int BindDouble(size_t index, double value)           = 0;
	virtual int BindString(size_t index, std::string_view value) = 0;

	template <typename First, typename Second>
	bool Execute(const std::pair<First, Second>& value)
	{
		return Execute(value.first, value.second);
	}

	template <typename... ARGS>
	bool Execute(const ARGS&... args)
	{
		auto binder = Binder();
		((binder << args), ...);
		return Execute();
	}

	template <typename... ARGS>
	bool Execute(const std::tuple<ARGS...>& value)
	{
		auto binder = Binder();
		std::apply(
			[&](const auto&... x) {
				((binder << x), ...);
			},
			value
		);
		return Execute();
	}

	template <typename T>
	BindStream operator<<(T value)
	{
		BindStream stream(*this, 0);
		stream << value;
		return stream;
	}

	BindStream Binder(const size_t index = 0)
	{
		return BindStream { *this, index };
	}

	int BindString(const size_t index, const QStringView value)
	{
		const auto str = value.toUtf8();
		return BindString(index, std::string_view { str.data(), static_cast<size_t>(str.size()) });
	}

	template <IsString T>
	int Bind(const size_t index, T value)
	{
		return BindString(index, value);
	}

	template <NotString T>
	int Bind(const size_t index, T value)
	{
		return BindImpl<T>(*this, index, value);
	}

	template <IsEnum T>
	int Bind(const size_t index, T value)
	{
		using underlying = typename std::underlying_type<T>::type;
		return BindImpl<underlying>(*this, index, static_cast<underlying>(value));
	}


	template <IsOptional T>
	int Bind(const size_t index, T value)
	{
		return value ? Bind<typename T::value_type>(index, *value) : Bind(index);
	}

	virtual int Bind(std::string_view name)                               = 0;
	virtual int BindInt(std::string_view name, int value)                 = 0;
	virtual int BindLong(std::string_view name, long long int value)      = 0;
	virtual int BindDouble(std::string_view name, double value)           = 0;
	virtual int BindString(std::string_view name, std::string_view value) = 0;

	int BindString(const std::string_view name, const QStringView value)
	{
		const auto str = value.toUtf8();
		return BindString(name, std::string_view { str.data(), static_cast<size_t>(str.size()) });
	}

	template <IsString T>
	int Bind(const std::string_view name, T value)
	{
		return BindString(name, value);
	}

	template <NotString T>
	int Bind(const std::string_view name, T value)
	{
		return BindImpl<T>(*this, name, value);
	}

	template <IsOptional T>
	int Bind(const std::string_view name, T value)
	{
		return value ? BindImpl<typename T::value_type>(*this, name, *value) : Bind(name);
	}
};

template <>
inline int BindImpl(ICommand& command, const size_t index, std::nullopt_t)
{
	return command.Bind(index);
}

template <>
inline int BindImpl(ICommand& command, const size_t index, const int value)
{
	return command.BindInt(index, value);
}

template <>
inline int BindImpl(ICommand& command, const size_t index, const long long int value)
{
	return command.BindLong(index, value);
}

template <>
inline int BindImpl(ICommand& command, const size_t index, const size_t value)
{
	return command.BindLong(index, static_cast<long long>(value));
}

template <>
inline int BindImpl(ICommand& command, const size_t index, const double value)
{
	return command.BindDouble(index, value);
}

template <>
inline int BindImpl(ICommand& command, const size_t index, const std::string_view value)
{
	return command.BindString(index, value);
}

template <>
inline int BindImpl(ICommand& command, const std::string_view name, const int value)
{
	return command.BindInt(name, value);
}

template <>
inline int BindImpl(ICommand& command, const std::string_view name, std::nullopt_t)
{
	return command.Bind(name);
}

template <>
inline int BindImpl(ICommand& command, const std::string_view name, const long long int value)
{
	return command.BindLong(name, value);
}

template <>
inline int BindImpl(ICommand& command, const std::string_view name, const size_t value)
{
	return command.BindLong(name, static_cast<long long>(value));
}

template <>
inline int BindImpl(ICommand& command, const std::string_view name, const double value)
{
	return command.BindDouble(name, value);
}

template <>
inline int BindImpl(ICommand& command, const std::string_view name, const std::string_view value)
{
	return command.BindString(name, value);
}

} // namespace HomeCompa::DB
