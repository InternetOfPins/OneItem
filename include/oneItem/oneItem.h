/**
 * @file oneItem.h
 * @author Rui Azevedo (neu-rah) (ruihfazevedo@gmail.com)
 * @brief HAPI based Item API
*/

#pragma once

#include <hapi/hapi.h>
#include <oneData/oneData.h>

namespace oneItem {

  using Depth=unsigned int;

  // item API+Def ------------------------------------------------------------------

  /// @brief hapi item, extending OneData
  /// @tparam Cfg : optional...
  template<typename Cfg=hapi::Nil>
  struct ItemAPI:oneData::DataAPI<Cfg>{
    //DataAPI is also providing some fallback
    using Base=oneData::DataAPI<Cfg>;
    template<typename Out>
    static constexpr Depth depth() {return 1;}
    [[nodiscard]] static constexpr bool enabled() {return true;}
    static constexpr void enable(bool=true) {}
    using Base::sync;
    template<typename Out> static constexpr void sync(Out&) {}
    static constexpr bool up() {return false;}
    static constexpr bool down() {return false;}
    static constexpr bool act() {return false;}
  };

  /// @brief define composition over ItemAPI
  /// @tparam ...OO 
  template<typename... OO>
  struct ItemDef:APIOf<ItemAPI<>,OO...>{
    using Base=APIOf<ItemAPI<>,OO...>;
    using Base::Base;
    using Types=hapi::Chain<ItemAPI<>,OO...>;  // includes API head so find<Q> splits correctly
    static constexpr const size_t size{sizeof...(OO)};
  };

  //stream output for items --
  template<typename Out,typename... OO>
  Out& operator<<(Out& out,const ItemDef<OO...>& o) {o.print(out);return out;}

  //---------------------------------------------------------------------------------------------
  template<auto id> struct Id {template<typename O> using Part=O;};
  template<auto V> inline constexpr hapi::SameAs<Id<V>> byId{};

  using ActionFunc=bool(&)();

  /// @brief calls a function on item activation; fn() returns true if handled
  template<ActionFunc action>
  struct Action {
    template<typename I>
    struct Part:I {
      using Base=I;
      using Base::Base;
      [[nodiscard]] static constexpr bool act() {return action();}
    };
  };

  /// @brief excludes inner components from print output; data is still accessible via get/set
  template<typename... II>
  struct Hidden {
    template<typename I>
    struct Part:hapi::Chain<II...>::template Part<I> {
      using Base=typename hapi::Chain<II...>::template Part<I>;
      using Base::Base;
      template<typename Out>
      void print(Out& out) const noexcept {I::print(out);}
      template<typename Out,typename Ctx>
      void printItem(Out& out,Ctx& ctx) noexcept {I::printItem(out,ctx);}
    };
  };

  /// @brief decorative (non-editable) wrapper: participates in print but not get/set
  template<typename... II>
  struct Decor {
    template<typename I>
    struct Part:hapi::Chain<II...>::template Part<I> {
      using Base=typename hapi::Chain<II...>::template Part<I>;
      using Type=typename I::Type;
      using Base::Base;
      Type get() const noexcept {return I::get();}
      void set(typename I::Type v) noexcept {I::set(v);}
    };
  };

  /// @brief enables or disables an item at compile time; runtime toggle via enable(bool)
  template<bool ens>
  struct EnDis {
    using Type = bool;
    template<typename I>
    struct Part:hapi::Chain<Hidden<oneData::Default<oneData::Bool,ens>>>::template Part<I> {
      using Base=typename hapi::Chain<Hidden<oneData::Default<oneData::Bool,ens>>>::template Part<I>;
      using Base::Base;
      void enable(bool e=true) {Base::set(e);}
      [[nodiscard]] bool enabled() {return Base::get();}
    };
  };

  /// @brief alternative representation for a value, pairing a Title with a Value.
  template<typename Title,typename Value>
  using Alias=hapi::Chain<Decor<Title>,Hidden<Value>>;

  /// @brief wraps inner components between a prefix (P) and suffix (S) in the HAPI chain
  template<typename P,typename S>
  struct Envelope {
    template<typename... OO>
    struct Of {template<typename O> using Part=hapi::Chain<P,OO...,S>;};
  };

};//namespace oneItem

// ItemDef<OO...>'s ::Types is already a literal hapi::Chain (transparent to
// Traverse), but a bare hapi::query<Q,ItemDef<OO...>> (not going through ::Types)
// was still opaque without this — oneMenu::ItemDef already has the equivalent
// specialization (OneMenu/include/oneMenu/menu/item.h), added here for parity.
template<typename Q,typename... OO>
constexpr const bool hapi::template query<Q,oneItem::template ItemDef<OO...>>{(hapi::template query<Q,OO>||...)};

// Same reasoning as oneMenu::ItemDef's own Traverse fix: the query<> bypass above
// only covers the bare hapi::query<Q,ItemDef<OO...>> form; anything reaching ItemDef
// through a container's ::Types-based Traverse recursion (StaticBody, JoinBody, Menu)
// still needs this to not go blind.
namespace hapi {
  template<typename Op,typename... OO>
  struct Traverse<Op, oneItem::ItemDef<OO...>> {
    using Beta = typename Op::template ApplyPack<typename Traverse<Op, OO>::Beta...>;
  };
}

// Hidden<II...>/Decor<II...>/EnDis<ens> are all the same Chain<...>::Part<I>-wrapping
// shape as oneMenu::MenuPrinter, opaque to hapi::query/Traverse without their own
// specialization. No confirmed live trigger today.
namespace hapi {
  template<typename Op, typename... II>
  struct Traverse<Op, oneItem::Hidden<II...>> {
    using Beta = typename Op::template ApplyPack<typename Traverse<Op, II>::Beta...>;
  };
  template<typename Op, typename... II>
  struct Traverse<Op, oneItem::Decor<II...>> {
    using Beta = typename Op::template ApplyPack<typename Traverse<Op, II>::Beta...>;
  };
  // EnDis<ens>::Part<I> wraps a single element, Hidden<oneData::Default<oneData::Bool,ens>>
  // — not a pack, so ApplyPack takes that one Beta directly rather than expanding II....
  template<typename Op, bool ens>
  struct Traverse<Op, oneItem::EnDis<ens>> {
    using Beta = typename Op::template ApplyPack<typename Traverse<Op, oneItem::Hidden<oneData::Default<oneData::Bool,ens>>>::Beta>;
  };
}

