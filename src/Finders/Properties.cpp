#include "finders/Properties.hpp"

namespace finders{

auto variant(Var&v,Structure st,int mc,u64 sd,int x,int z,int id) -> int{
	return getVariant(&v,raw(st),mc,sd,x,z,id);
}

auto end_city_pieces(std::span<Pc> pcs,u64 sd,int cx,int cz) -> int{
	return getEndCityPieces(pcs.data(),sd,cx,cz);
}

auto fortress_pieces(std::span<Pc> pcs,int mc,u64 sd,int cx,int cz) -> int{
	return getFortressPieces(pcs.data(),static_cast<int>(pcs.size()),mc,sd,cx,
							 cz);
}

auto house_list(std::span<int,HOUSE_NUM> out,u64 sd,int cx,int cz) -> u64{
	return getHouseList(out.data(),sd,cx,cz);
}

} 
