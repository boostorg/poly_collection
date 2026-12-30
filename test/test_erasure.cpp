/* Copyright 2016-2026 Joaquin M Lopez Munoz.
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 *
 * See http://www.boost.org/libs/poly_collection for library home page.
 */

#include "test_erasure.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/mpl/vector/vector10.hpp>
#include <boost/poly_collection/any_collection.hpp>
#include <boost/type_erasure/builtin.hpp>
#include <iterator>
#include <stdexcept>
#include "any_types.hpp"
#include "base_types.hpp"
#include "function_types.hpp"
#include "variant_types.hpp"
#include "test_utilities.hpp"

using namespace test_utilities;

namespace{

struct throwing_move_assign
{
  int   v;
  bool* armed;

  throwing_move_assign(int n,bool* a)noexcept:v{n},armed{a}{}
  throwing_move_assign(const throwing_move_assign& x)noexcept:
    v{x.v},armed{x.armed}{}
  throwing_move_assign(throwing_move_assign&& x)noexcept:
    v{x.v},armed{x.armed}{}

  throwing_move_assign& operator=(const throwing_move_assign& x)
  {
    if(armed&&*armed)throw std::runtime_error{"assign"};
    v=x.v;
    armed=x.armed;
    return *this;
  }

  throwing_move_assign& operator=(throwing_move_assign&& x)
  {
    if(armed&&*armed)throw std::runtime_error{"move assign"};
    v=x.v;
    armed=x.armed;
    return *this;
  }
};

void test_split_segment_throwing_erase()
{
  /* single-element erase must not desynchronize index and store when
   * element move-assignment throws.
   */

  using concept_=boost::mpl::vector2<
    boost::type_erasure::destructible<>,
    boost::type_erasure::copy_constructible<>
  >;
  using collection=boost::poly_collection::any_collection<concept_>;

  bool       armed=false;
  collection c;
  c.reserve<throwing_move_assign>(3);
  c.emplace<throwing_move_assign>(1,&armed);
  c.emplace<throwing_move_assign>(2,&armed);

  armed=true;
  for(int k=0;k<3;++k){
    bool threw=false;
    try{
      c.erase(c.begin<throwing_move_assign>());
    }
    catch(const std::runtime_error&){
      threw=true;
    }
    BOOST_TEST(threw);
  }
  armed=false;

  BOOST_TEST(c.size()==2);
  BOOST_TEST(std::distance(c.begin(),c.end())==2);
  c.clear();
  BOOST_TEST(c.empty());
}

} /* anonymous namespace */

template<typename Type,typename PolyCollection>
void test_local_erase(const PolyCollection& p2)
{
  using size_type=typename PolyCollection::size_type;

  for(size_type i=0;i<p2.template size<Type>();++i){
    PolyCollection p3=p2;
    auto it3=p3.erase(std::next(p3.template cbegin<Type>(),i));
    BOOST_TEST(
      std::distance(p3.template begin<Type>(),it3)==(std::ptrdiff_t)i);
    BOOST_TEST(p3.template size<Type>()==p2.template size<Type>()-1);

    PolyCollection p4=p2;
    auto it4=p4.erase(std::next(p4.template begin<Type>(),i));
    BOOST_TEST(
      std::distance(p4.template begin<Type>(),it4)==(std::ptrdiff_t)i);
    BOOST_TEST(p4.template size<Type>()==p2.template size<Type>()-1);
  }  
}

template<typename Type,typename PolyCollection>
void test_local_range_erase(const PolyCollection& p2)
{
  using size_type=typename PolyCollection::size_type;

  for(size_type i=0;i<=p2.template size<Type>();++i){
    for(size_type j=i;j<=p2.template size<Type>();++j){
      PolyCollection p3=p2;
      auto first3=std::next(p3.template cbegin<Type>(),i),
           last3=std::next(p3.template cbegin<Type>(),j);
      auto it3=p3.erase(first3,last3);
      BOOST_TEST(
        std::distance(p3.template begin<Type>(),it3)==(std::ptrdiff_t)i);
      BOOST_TEST(p3.template size<Type>()==p2.template size<Type>()-(j-i));

      PolyCollection p4=p2;
      auto first4=std::next(p4.template begin<Type>(),i),
           last4=std::next(p4.template begin<Type>(),j);
      auto it4=p4.erase(first4,last4);
      BOOST_TEST(
        std::distance(p4.template begin<Type>(),it4)==(std::ptrdiff_t)i);
      BOOST_TEST(p4.template size<Type>()==p2.template size<Type>()-(j-i));
    }
  }
}

template<typename Type,typename PolyCollection>
void test_local_clear(const PolyCollection& p2)
{
  PolyCollection p=p2;
  p.template clear<Type>();
  BOOST_TEST(p.template empty<Type>());
  BOOST_TEST(p.size()==p2.size()-p2.template size<Type>());
}

template<typename PolyCollection,typename ValueFactory,typename... Types>
void test_erasure()
{
  using size_type=typename PolyCollection::size_type;

  PolyCollection p,p2;
  ValueFactory   v;

  fill<constraints<is_copy_constructible>,Types...>(p2,v,5);
  auto sit=p2.segment_traversal().begin();
  p2.clear(sit->type_info());
  ++sit;++sit;
  p2.clear(sit->type_info());

  for(size_type i=0;i<p2.size();++i){
    p=p2;
    auto it=p.erase(std::next(p.cbegin(),i));
    BOOST_TEST(std::distance(p.begin(),it)==(std::ptrdiff_t)i);
    BOOST_TEST(p.size()==p2.size()-1);
  }

  for(auto s:p2.segment_traversal()){
    auto& info=s.type_info();
    for(size_type i=0;i<p2.size(info);++i){
      p=p2;
      auto it=p.erase(std::next(p.cbegin(info),i));
      BOOST_TEST(std::distance(p.begin(info),it)==(std::ptrdiff_t)i);
      BOOST_TEST(p.size(info)==p2.size(info)-1);
    }
  }

  do_((
    is_registered<Types>(p2)?test_local_erase<Types>(p2),0:0)...);

  for(size_type i=0;i<=p2.size();++i){
    for(size_type j=i;j<=p2.size();++j){
      p=p2;
      auto first=std::next(p.cbegin(),i),
            last=std::next(p.cbegin(),j);
      auto it=p.erase(first,last);
      BOOST_TEST(std::distance(p.begin(),it)==(std::ptrdiff_t)i);
      BOOST_TEST(p.size()==p2.size()-(j-i));
    }
  }

  for(auto s:p2.segment_traversal()){
    auto& info=s.type_info();
    for(size_type i=0;i<=p2.size(info);++i){
      for(size_type j=i;j<=p2.size(info);++j){
        p=p2;
        auto first=std::next(p.cbegin(info),i),
              last=std::next(p.cbegin(info),j);
        auto it=p.erase(first,last);
        BOOST_TEST(std::distance(p.begin(info),it)==(std::ptrdiff_t)i);
        BOOST_TEST(p.size(info)==p2.size(info)-(j-i));
      }
    }
  }

  do_((is_registered<Types>(p2)?
    test_local_range_erase<Types>(p2),0:0)...);

  p=p2;
  p.clear();
  BOOST_TEST(p.empty());

  for(auto s:p2.segment_traversal()){
    auto& info=s.type_info();
    p=p2;
    p.clear(info);
    BOOST_TEST(p.empty(info));
    BOOST_TEST(p.size()==p2.size()-p2.size(info));
  }

  do_((is_registered<Types>(p2)?
    test_local_clear<Types>(p2),0:0)...);
}

void test_erasure()
{
  test_erasure<
    any_types::collection,auto_increment,
    any_types::t1,any_types::t2,any_types::t3,
    any_types::t4,any_types::t5>();
  test_erasure<
    base_types::collection,auto_increment,
    base_types::t1,base_types::t2,base_types::t3,
    base_types::t4,base_types::t5>();
  test_erasure<
    function_types::collection,auto_increment,
    function_types::t1,function_types::t2,function_types::t3,
    function_types::t4,function_types::t5>();
  test_erasure<
    variant_types::collection,auto_increment,
    variant_types::t1,variant_types::t2,variant_types::t3,
    variant_types::t4,variant_types::t5>();

  test_erasure<
    any_types::unordered_collection,auto_increment,
    any_types::t1,any_types::t2,any_types::t3,
    any_types::t4,any_types::t5>();
  test_erasure<
    base_types::unordered_collection,auto_increment,
    base_types::t1,base_types::t2,base_types::t3,
    base_types::t4,base_types::t5>();
  test_erasure<
    function_types::unordered_collection,auto_increment,
    function_types::t1,function_types::t2,function_types::t3,
    function_types::t4,function_types::t5>();
  test_erasure<
    variant_types::unordered_collection,auto_increment,
    variant_types::t1,variant_types::t2,variant_types::t3,
    variant_types::t4,variant_types::t5>();

  test_split_segment_throwing_erase();
}
