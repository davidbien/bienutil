#pragma once

//          Copyright David Lawrence Bien 1997 - 2021.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt).

// strwrsv.h
// String with reserve buffer.
// dbien : 02APR2020
// Wraps std::basic_string<> or any object generic with std::basic_string<>.

#include <string>
#include <compare>
#include <new>

__BIENUTIL_BEGIN_NAMESPACE

// StrWRsv:
// String with reserve. A string shorter than the reserve is kept in the buffer, its length in the buffer's last element
//  as the room left - t_kstReserve - 1 - length - which is 0, the terminator, when the buffer is full; a longer string
//  is a string object made in the buffer, and the last element is then the greatest value of a character. A NUL is a
//  character of the string like any other ( JSON's \u0000 ): the length is never taken from the first NUL.
template <class t_tyStrBase = std::string, typename t_tyStrBase::size_type t_kstReserve = 48>
class StrWRsv
{
  typedef StrWRsv _tyThis;
  static_assert(t_kstReserve - 1 >= sizeof(t_tyStrBase)); // We reserve a single byte for flags.
  static_assert(t_kstReserve - 1 < (std::numeric_limits<std::make_unsigned_t<typename t_tyStrBase::value_type>>::max)()); // The room left is never the flag of a string object.
public:
  typedef typename t_tyStrBase::value_type value_type;
  typedef typename t_tyStrBase::size_type size_type;
  typedef value_type _tyChar;
  typedef typename std::make_unsigned<_tyChar>::type _tyUnsignedChar;

  // We can't just provide a forwarding constructor because we want to be able to capture the cases where
  // we are initialized from a small enough string to use the reserve buffer.
  // So we'll provide some functionality now and we probably will have to add functionality later.

  StrWRsv()
  {
    Assert(!FHasStringObj());
    _SetBufferLength(0);
  }
  StrWRsv(StrWRsv const &_r)
  {
    Assert(!FHasStringObj());
    _SetBufferLength(0);
    assign(_r.c_str(), _r.length());
  }
  StrWRsv(StrWRsv &&_rr)
  {
    Assert(!FHasStringObj());
    _SetBufferLength(0);
    swap(_rr);
  }
  StrWRsv(const _tyChar *_psz)
  {
    Assert(!FHasStringObj());
    _SetBufferLength(0);
    if (!_psz)
      return;
    assign(_psz);
  }
  StrWRsv(t_tyStrBase const &_rstr)
  {
    Assert(!FHasStringObj());
    _SetBufferLength(0);
    assign(_rstr.c_str(), _rstr.length());
  }
  StrWRsv(t_tyStrBase && _rrstr)
  {
    Assert(!FHasStringObj());
    _SetBufferLength(0);
    *this = std::move(_rrstr);
  }
  ~StrWRsv()
  {
    _ClearStrObj();
  }
  _tyThis &operator=(_tyThis const &_r)
  {
    if (this != &_r)
      assign(_r.c_str(), _r.length());
    return *this;
  }
  _tyThis &operator=(_tyThis &&_rr)
  {
    if (this != &_rr)
    {
      clear();
      swap(_rr);
    }
    return *this;
  }
  _tyThis &operator=(t_tyStrBase const &_rstr)
  {
    assign(_rstr.c_str(), _rstr.length());
    return *this;
  }
  _tyThis &operator=(t_tyStrBase &&_rrstr)
  {
    // A short string goes in the buffer: a string object is only ever of a string too long for the buffer - one which a
    //  std::basic_string keeps outside of itself, so that the object may be moved with memcpy() - see swap().
    if (_rrstr.length() < t_kstReserve)
      assign(_rrstr.c_str(), _rrstr.length());
    else if (FHasStringObj())
      _PGetStrBase()->swap(_rrstr);
    else
    {
      new ((void *)m_rgtcBuffer) t_tyStrBase(std::move(_rrstr));
      SetHasStringObj();
    }
    return *this;
  }
  _tyThis &operator=(const _tyChar *_psz)
  {
    assign(_psz);
    return *this;
  }
  // The characters in a buffer are swapped as bytes; a string object is moved as a string object - a std::basic_string
  //  may point within itself ( libstdc++'s short strings, MSVC's debug proxy ) and is not to be moved with memcpy().
  void swap(_tyThis &_r)
  {
    if (this == &_r)
      return;
    if (!FHasStringObj() && !_r.FHasStringObj())
    {
      _tyChar rgtcBuffer[t_kstReserve];
      memcpy(rgtcBuffer, _r.m_rgtcBuffer, sizeof(m_rgtcBuffer));
      memcpy(_r.m_rgtcBuffer, m_rgtcBuffer, sizeof(m_rgtcBuffer));
      memcpy(m_rgtcBuffer, rgtcBuffer, sizeof(m_rgtcBuffer));
    }
    else if (FHasStringObj() && _r.FHasStringObj())
      _PGetStrBase()->swap(*_r._PGetStrBase());
    else
    {
      _tyThis &rObj = FHasStringObj() ? *this : _r;
      _tyThis &rBuf = FHasStringObj() ? _r : *this;
      _tyChar rgtcBuffer[t_kstReserve];
      memcpy(rgtcBuffer, rBuf.m_rgtcBuffer, sizeof(m_rgtcBuffer)); // the characters, and the flags: none.
      new ((void *)rBuf.m_rgtcBuffer) t_tyStrBase(std::move(*rObj._PGetStrBase())); // moving a string doesn't throw.
      rBuf.SetHasStringObj();
      rObj._ClearStrObj();
      memcpy(rObj.m_rgtcBuffer, rgtcBuffer, sizeof(m_rgtcBuffer));
    }
  }

  const _tyChar *c_str() const
  {
    return FHasStringObj() ? _PGetStrBase()->c_str() : m_rgtcBuffer;
  }
  // As std::basic_string's: what JsoValue's SetStringValue() reads of any string it is given ( MSVC compiles that
  //  for a StrWRsv in xmlp's lexer ).
  const _tyChar *data() const
  {
    return c_str();
  }
  size_type length() const
  {
    return FHasStringObj() ? _PGetStrBase()->length() : size_type(t_kstReserve - 1 - UFlags());
  }
  // The string in the buffer is _stLen characters: its terminator, and the room left in the last element ( one and the
  //  same element when the buffer is full ).
  void _SetBufferLength(size_type _stLen)
  {
    Assert(_stLen < t_kstReserve);
    m_rgtcBuffer[_stLen] = 0;
    m_rgtcBuffer[t_kstReserve - 1] = _tyChar(t_kstReserve - 1 - _stLen);
  }

  void _ClearFlags()
  {
    m_rgtcBuffer[t_kstReserve - 1] = 0;
  }
  _tyUnsignedChar UFlags() const
  {
    return static_cast<_tyUnsignedChar>(m_rgtcBuffer[t_kstReserve - 1]);
  }
  bool FHasStringObj() const
  {
    return UFlags() == (std::numeric_limits<_tyUnsignedChar>::max)();
  }
  void SetHasStringObj()
  {
    m_rgtcBuffer[t_kstReserve - 1] = (std::numeric_limits<_tyUnsignedChar>::max)();
  }
  void ClearHasStringObj()
  {
    _ClearFlags();
  }

  void _ClearStrObj()
  {
    if (FHasStringObj())
    {
      _ClearFlags();                  // Ensure that we don't double destruct somehow.
      _PGetStrBase()->~t_tyStrBase(); // destructors should never throw.
    }
  }
  void clear()
  {
    _ClearStrObj();
    _SetBufferLength(0);
  }
  // As std::basic_string::resize(): the characters there are kept, those added are _ch.
  void resize(size_type _stLen, _tyChar _ch = 0)
  {
    const size_type stLenCur = length();
    if (_stLen < t_kstReserve)
    {
      if (FHasStringObj())
      {
        _tyChar rgtcKeep[t_kstReserve];
        const size_type stKeep = (std::min)(stLenCur, _stLen);
        memcpy(rgtcKeep, _PGetStrBase()->c_str(), stKeep * sizeof(_tyChar));
        _ClearStrObj();
        memcpy(m_rgtcBuffer, rgtcKeep, stKeep * sizeof(_tyChar));
      }
      for (size_type st = stLenCur; st < _stLen; ++st)
        m_rgtcBuffer[st] = _ch;
      _SetBufferLength(_stLen);
    }
    else if (FHasStringObj())
    {
      _PGetStrBase()->resize(_stLen, _ch);
    }
    else
    {
      t_tyStrBase str(m_rgtcBuffer, stLenCur); // may throw.
      str.resize(_stLen, _ch);
      new ((void *)m_rgtcBuffer) t_tyStrBase(std::move(str));
      SetHasStringObj(); // throw-safe.
    }
  }

  _tyThis &assign(const _tyChar *_psz, size_type _stLen = (std::numeric_limits<size_type>::max)())
  {
    if (!_psz)
      THROWNAMEDEXCEPTION("null _psz.");
    if ((std::numeric_limits<size_type>::max)() == _stLen)
      _stLen = StrNLen(_psz);
    if (_stLen < t_kstReserve)
    {
      _ClearStrObj();
      memmove(m_rgtcBuffer, _psz, _stLen * sizeof(_tyChar)); // account for possible overlap.
      _SetBufferLength(_stLen);
    }
    else if (FHasStringObj())
    {
      // Then reuse the existing string object for speed:
      _PGetStrBase()->assign(_psz, _stLen);
    }
    else
    {
      new ((void *)m_rgtcBuffer) t_tyStrBase(_psz, _stLen); // may throw.
      SetHasStringObj();                                    // throw-safe.
    }
    return *this;
  }
  _tyThis &assign(const _tyChar *_pszBegin, const _tyChar *_pszEnd)
  {
    return assign(_pszBegin, size_type(_pszEnd - _pszBegin));
  }
  _tyThis &assign(_tyThis const &_r)
  {
    return assign(_r.c_str(), _r.length());
  }
  _tyThis &assign(_tyThis &&_rr)
  {
    clear();
    swap(_rr);
    return *this;
  }

  _tyThis &operator+=(const _tyChar *_psz)
  {
    return append(_psz, StrNLen(_psz));
  }
  _tyThis &append(const _tyChar *_psz, size_type _stLenAdd)
  {
    if (!FHasStringObj())
    {
      size_type stLenCur = length();
      if (stLenCur + _stLenAdd < t_kstReserve)
      {
        memmove(m_rgtcBuffer + stLenCur, _psz, _stLenAdd * sizeof(_tyChar));
        _SetBufferLength(stLenCur + _stLenAdd);
      }
      else
      {
        t_tyStrBase str; // may throw.
        str.reserve(stLenCur + _stLenAdd);
        str.append(m_rgtcBuffer, stLenCur);
        str.append(_psz, _stLenAdd);
        new ((void *)m_rgtcBuffer) t_tyStrBase(std::move(str));
        SetHasStringObj(); // throw-safe.
      }
    }
    else
    {
      _PGetStrBase()->append(_psz, _stLenAdd);
    }
    return *this;
  }

  _tyChar const &operator[](size_type _st) const
  {
    Assert(_st <= length());
    return FHasStringObj() ? (*_PGetStrBase())[_st] : m_rgtcBuffer[_st];
  }
  _tyChar &operator[](size_type _st)
  {
    Assert(_st <= length());
    return FHasStringObj() ? (*_PGetStrBase())[_st] : m_rgtcBuffer[_st];
  }

  std::strong_ordering operator<=>(_tyThis const &_r) const
  {
    return ICompare(_r);
  }
  // By all the characters of each: where neither has a NUL, the order of ICompareStr() - the shorter one's terminator,
  //  0, compared with the longer one's character there ( a char of 0x80 or more is less than 0 where char is signed ).
  std::strong_ordering ICompare(_tyThis const &_r) const
  {
    const _tyChar *pcLeft = c_str(), *pcRight = _r.c_str();
    const size_type stLeft = length(), stRight = _r.length();
    for (size_type st = 0;; ++st)
    {
      const bool fLeftEnd = st >= stLeft, fRightEnd = st >= stRight;
      if (fLeftEnd && fRightEnd)
        return std::strong_ordering::equal;
      const _tyChar tchLeft = fLeftEnd ? _tyChar(0) : pcLeft[st], tchRight = fRightEnd ? _tyChar(0) : pcRight[st];
      if (tchLeft != tchRight)
        return (tchLeft < tchRight) ? std::strong_ordering::less : std::strong_ordering::greater;
      if (fLeftEnd) // The right has a NUL here and goes on.
        return std::strong_ordering::less;
      if (fRightEnd)
        return std::strong_ordering::greater;
    }
  }
  bool operator<(_tyThis const &_r) const
  {
    return ICompare(_r) < 0;
  }
  bool operator<=(_tyThis const &_r) const
  {
    return ICompare(_r) <= 0;
  }
  bool operator>(_tyThis const &_r) const
  {
    return ICompare(_r) > 0;
  }
  bool operator>=(_tyThis const &_r) const
  {
    return ICompare(_r) >= 0;
  }
  bool operator==(_tyThis const &_r) const
  {
    return ICompare(_r) == 0;
  }
  bool operator!=(_tyThis const &_r) const
  {
    return ICompare(_r) != 0;
  }
  friend std::ostream &operator<<(typename std::ostream &_ros, const _tyThis &_r)
  {
    typename std::ostream::sentry s(_ros);
    if (s)
      _ros.write(_r.c_str(), _r.length());
    return _ros;
  }
protected:
  // The string object made in the buffer by placement new: std::launder, since the buffer is an array of characters
  //  and the object is not reached through the pointer new gave.
  t_tyStrBase *_PGetStrBase()
  {
    return std::launder(reinterpret_cast<t_tyStrBase *>(m_rgtcBuffer));
  }
  const t_tyStrBase *_PGetStrBase() const
  {
    return std::launder(reinterpret_cast<const t_tyStrBase *>(m_rgtcBuffer));
  }

  // Aligned as the string object which may be made in it: an array of characters is aligned as a character, and a
  //  StrWRsv after a smaller member - or in a node of a container, or in JsoValue's buffer - put the string at an
  //  address of 1 or 4, undefined on every processor ( the undefined behavior sanitizer found it; a compiler may move
  //  it with an instruction which faults there ). alignas is C++11's: clang, gcc and MSVC alike. For the default
  //  reserve of 48 characters the size is unchanged - 48 is a multiple of 8 - only the alignment grows.
  alignas(t_tyStrBase) _tyChar m_rgtcBuffer[t_kstReserve]{}; // This may contain a null terminated string or it may contain the string object.
                                        // The last element is the room left, t_kstReserve - 1 - length, when we are using the buffer, and the greatest value (-1) when there is a string lifetime present.
};

__BIENUTIL_END_NAMESPACE

namespace std
{
__BIENUTIL_USING_NAMESPACE
  template <class t_tyStrBase, typename t_tyStrBase::size_type t_kstReserve >
  void swap(StrWRsv< t_tyStrBase, t_kstReserve >& _rl, StrWRsv< t_tyStrBase, t_kstReserve >& _rr)
  {
    _rl.swap(_rr);
  }
}
