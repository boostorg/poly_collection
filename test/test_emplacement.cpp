/* Copyright 2016-2026 Joaquin M Lopez Munoz.
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 *
 * See http://www.boost.org/libs/poly_collection for library home page.
 */

#include "test_emplacement.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/mpl/vector/vector10.hpp>
#include <boost/poly_collection/any_collection.hpp>
#include <boost/type_erasure/builtin.hpp>
#include <memory>
#include <new>
#include "any_types.hpp"
#include "base_types.hpp"
#include "function_types.hpp"
#include "variant_types.hpp"
#include "non_moveable.hpp"
#include "test_utilities.hpp"

using namespace test_utilities;

namespace{

struct split_alloc_control
{
  bool fail;
  split_alloc_control():fail{false}{}
};

template<typename T>
struct split_controlled_allocator
{
  using value_type      = T;
  using pointer         = T*;
  using const_pointer   = const T*;
  using reference       = T&;
  using const_reference = const T&;
  using size_type       = std::size_t;
  using difference_type = std::ptrdiff_t;

  split_alloc_control* ctrl;

  explicit split_controlled_allocator(split_alloc_control* c)noexcept:ctrl{c}{}
  template<typename U>
  split_controlled_allocator(
    const split_controlled_allocator<U>& x)noexcept:ctrl{x.ctrl}{}

  template<typename U>
  struct rebind{using other=split_controlled_allocator<U>;};

  T* allocate(std::size_t n)
  {
    if(ctrl&&ctrl->fail)throw std::bad_alloc{};
    return std::allocator<T>{}.allocate(n);
  }

  void deallocate(T* p,std::size_t n)noexcept
  {
    std::allocator<T>{}.deallocate(p,n);
  }

  template<typename U>
  bool operator==(const split_controlled_allocator<U>& x)const noexcept
  {
    return ctrl==x.ctrl;
  }

  template<typename U>
  bool operator!=(const split_controlled_allocator<U>& x)const noexcept
  {
    return ctrl!=x.ctrl;
  }
};

void test_split_segment_index_capacity()
{
  /* split_segment constructors must maintain i.capacity()>=s.capacity()+1
   * so that the first insertion into reserved capacity does not reallocate i.
   */

  using concept_=boost::mpl::vector2<
    boost::type_erasure::destructible<>,
    boost::type_erasure::copy_constructible<>
  >;
  using value_type=boost::poly_collection::any_collection<concept_>::value_type;
  using collection=boost::poly_collection::any_collection<
    concept_,split_controlled_allocator<value_type>
  >;

  split_alloc_control ctrl;
  split_controlled_allocator<value_type> al{&ctrl};

  {
    collection c{al};
    c.register_types<int>();

    ctrl.fail=true;
    c.emplace<int>(42);
    ctrl.fail=false;

    BOOST_TEST(c.size()==1);
    BOOST_TEST(c.size<int>()==1);
    c.erase(c.begin<int>());
    c.clear();
    BOOST_TEST(c.empty());
  }
  {
    collection c1{al};
    c1.register_types<int>();
    collection c2{c1};

    ctrl.fail=true;
    c2.emplace<int>(42);
    ctrl.fail=false;

    BOOST_TEST(c2.size()==1);
    BOOST_TEST(c2.size<int>()==1);
    c2.erase(c2.begin<int>());
    c2.clear();
    BOOST_TEST(c2.empty());
  }
}

} /* anonymous namespace */

template<typename PolyCollection,typename ValueFactory,typename... Types>
void test_emplacement(std::false_type /* unordered */)
{
  {
    using type=first_of<
      constraints<
        is_constructible_from_int,is_not_move_constructible,
        is_not_move_assignable,
        is_equality_comparable
      >,
      Types...
    >;
    using iterator=typename PolyCollection::iterator;
    using local_iterator=
      typename PolyCollection::template local_iterator<type>;

    PolyCollection p;

    iterator it=p.template emplace<type>(4);
    BOOST_TEST(*p.template begin<type>()==type{4});
    BOOST_TEST(&*it==&*p.begin(typeid_<type>(p)));

    iterator it2=p.template emplace_hint<type>(it,3);
    BOOST_TEST(*local_iterator(it2)==type{3});

    iterator it3=p.template emplace_hint<type>(p.cend(),5);
    BOOST_TEST(*local_iterator(it3)==type{5});
  }
  {
    using type=first_of<
      constraints<is_default_constructible>,
      Types...
    >;

    PolyCollection p;

    p.template emplace<type>();
    p.template emplace_hint<type>(p.begin());
    p.template emplace_hint<type>(p.cend());
    BOOST_TEST(p.size()==3);
  }
  {
    using type=first_of<
      constraints<is_not_copy_constructible>,
      Types...
    >;

    PolyCollection p;
    ValueFactory   v;

    p.template emplace<type>(v.template make<type>());
    p.template emplace_hint<type>(p.begin(),v.template make<type>());
    p.template emplace_hint<type>(p.cend(),v.template make<type>());
    BOOST_TEST(p.size()==3);
  }
}

template<typename PolyCollection,typename ValueFactory,typename... Types>
void test_emplacement(std::true_type /* ordered */)
{
  {
    using type=first_of<
      constraints<
        is_constructible_from_int,is_not_copy_constructible,
        is_not_copy_assignable,
        is_equality_comparable
      >,
      Types...
    >;
    using iterator=typename PolyCollection::iterator;
    using local_base_iterator=typename PolyCollection::local_base_iterator;
    using local_iterator=
      typename PolyCollection::template local_iterator<type>;

    PolyCollection p;

    iterator it=p.template emplace<type>(4);
    BOOST_TEST(*p.template begin<type>()==type{4});
    BOOST_TEST(&*it==&*p.begin(typeid_<type>(p)));

    iterator it2=p.template emplace_hint<type>(it,3);
    BOOST_TEST(*p.template begin<type>()==type{3});
    BOOST_TEST(&*it2==&*p.begin(typeid_<type>(p)));

    iterator it3=p.template emplace_hint<type>(p.cend(),5);
    BOOST_TEST(*(p.template end<type>()-1)==type{5});
    BOOST_TEST(&*it3==&*(p.end(typeid_<type>(p))-1));

    local_base_iterator lbit=
      p.template emplace_pos<type>(p.begin(typeid_<type>(p)),2);
    BOOST_TEST(*static_cast<local_iterator>(lbit)==type{2});
    BOOST_TEST(lbit==p.begin(typeid_<type>(p)));

    local_base_iterator lbit2=
      p.template emplace_pos<type>(p.cend(typeid_<type>(p)),6);
    BOOST_TEST(*static_cast<local_iterator>(lbit2)==type{6});
    BOOST_TEST(lbit2==p.end(typeid_<type>(p))-1);

    local_iterator lit=p.emplace_pos(p.template begin<type>(),1);
    BOOST_TEST(*lit==type{1});
    BOOST_TEST(lit==p.template begin<type>());

    local_iterator lit2=p.emplace_pos(p.template cend<type>(),7);
    BOOST_TEST(*lit2==type{7});
    BOOST_TEST(lit2==p.template end<type>()-1);
  }
  {
    using type=first_of<
      constraints<is_default_constructible>,
      Types...
    >;

    PolyCollection p;

    p.template emplace<type>();
    p.template emplace_hint<type>(p.begin());
    p.template emplace_hint<type>(p.cend());
    p.template emplace_pos<type>(p.begin(typeid_<type>(p)));
    p.template emplace_pos<type>(p.cend(typeid_<type>(p)));
    p.emplace_pos(p.template begin<type>());
    p.emplace_pos(p.template cend<type>());
    BOOST_TEST(p.size()==7);
  }
  {
    using type=first_of<
      constraints<is_not_copy_constructible>,
      Types...
    >;

    PolyCollection p;
    ValueFactory   v;

    p.template emplace<type>(v.template make<type>());
    p.template emplace_hint<type>(p.begin(),v.template make<type>());
    p.template emplace_hint<type>(p.cend(),v.template make<type>());
    p.template emplace_pos<type>(
      p.begin(typeid_<type>(p)),v.template make<type>());
    p.template emplace_pos<type>(
      p.cend(typeid_<type>(p)),v.template make<type>());
    p.emplace_pos(p.template begin<type>(),v.template make<type>());
    p.emplace_pos(p.template cend<type>(),v.template make<type>());
    BOOST_TEST(p.size()==7);
  }
}

template<typename PolyCollection,typename ValueFactory,typename... Types>
void test_emplacement()
{
  test_emplacement<PolyCollection,ValueFactory,Types...>(
    is_ordered_collection<PolyCollection>{});
}

void test_emplacement()
{
  test_emplacement<
    any_types::collection,auto_increment,
    any_types::t1,any_types::t2,any_types::t3,
    any_types::t4,any_types::t5>();
  test_emplacement<
    base_types::collection,auto_increment,
    base_types::t1,base_types::t2,base_types::t3,
    base_types::t4,base_types::t5>();
  test_emplacement<
    function_types::collection,auto_increment,
    function_types::t1,function_types::t2,function_types::t3,
    function_types::t4,function_types::t5>();
  test_emplacement<
    variant_types::collection,auto_increment,
    variant_types::t1,variant_types::t2,variant_types::t3,
    variant_types::t4,variant_types::t5>();

  test_emplacement<
    any_types::unordered_collection,auto_increment,
    any_types::t1,any_types::t2,any_types::t3,
    any_types::t4,any_types::t5,non_moveable<any_types::t1>>();
  test_emplacement<
    base_types::unordered_collection,auto_increment,
    base_types::t1,non_moveable<base_types::t2>,base_types::t3,
    base_types::t4,base_types::t5>();
  test_emplacement<
    function_types::unordered_collection,auto_increment,
    function_types::t1,non_moveable<function_types::t2>,
    function_types::t3,function_types::t4,function_types::t5>();
  test_emplacement<
    variant_types::extended_unordered_collection,auto_increment,
    variant_types::t1,variant_types::t2,non_moveable<variant_types::t2>,
    variant_types::t3,variant_types::t4,variant_types::t5>();

  test_split_segment_index_capacity();
}
