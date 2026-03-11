#include "App.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace query{

namespace{

auto splitPath(std::string_view path) -> std::vector<std::string>{
	std::vector<std::string> out;
	std::string cur;
	for(char ch : path){
		if(std::isspace((unsigned char)ch)){
			if(!cur.empty()){
				out.push_back(cur);
				cur.clear();
			}
			continue;
		}
		cur.push_back(ch);
	}
	if(!cur.empty())
		out.push_back(cur);
	return out;
}

auto startsWith(std::string_view text,std::string_view pref) -> bool{
	return text.size()>=pref.size()&&text.substr(0,pref.size())==pref;
}

} 

ArgParser::ArgParser(std::string prog,std::string sum,std::string det,
					 std::string epi)
	:prog_(std::move(prog)),sum_(std::move(sum)),det_(std::move(det)),
	 epi_(std::move(epi)){
}

void ArgParser::flag(std::initializer_list<std::string_view> names,
					 std::string help,Flag fn){
	Opt opt{};
	opt.help=std::move(help);
	opt.flag=std::move(fn);
	for(std::string_view name : names)
		opt.names.emplace_back(name);
	opts_.push_back(std::move(opt));
}

void ArgParser::opt(std::initializer_list<std::string_view> names,
					std::string meta,std::string help,Act fn){
	Opt opt{};
	opt.meta=std::move(meta);
	opt.help=std::move(help);
	opt.takesValue=true;
	opt.act=std::move(fn);
	for(std::string_view name : names)
		opt.names.emplace_back(name);
	opts_.push_back(std::move(opt));
}

void ArgParser::pos(std::string name,std::string help,Act fn,bool req){
	pos_.push_back({std::move(name),std::move(help),req,std::move(fn)});
}

auto ArgParser::findOpt(std::string_view name) -> Opt*{
	for(auto&opt : opts_){
		for(const std::string&cur : opt.names){
			if(cur==name)
				return &opt;
		}
	}
	return nullptr;
}

auto ArgParser::findOpt(std::string_view name) const -> const Opt*{
	for(const auto&opt : opts_){
		for(const std::string&cur : opt.names){
			if(cur==name)
				return &opt;
		}
	}
	return nullptr;
}

auto ArgParser::parse(Args args) -> ParseResult{
	ParseResult res{};
	std::size_t pi=0;
	bool posOnly=false;
	for(std::size_t i=0;i<args.size();i++){
		const std::string_view arg=args[i];
		if(arg=="-h"||arg=="--help"){
			res.help=true;
			continue;
		}
		if(arg=="--"){
			posOnly=true;
			continue;
		}
		if(!posOnly&&startsWith(arg,"-")){
			std::string_view key=arg;
			std::string_view val;
			const std::size_t eq=arg.find('=');
			if(eq!=std::string_view::npos){
				key=arg.substr(0,eq);
				val=arg.substr(eq+1);
			}
			Opt*opt=findOpt(key);
			if(opt==nullptr){
				res.ok=false;
				res.err="unknown option: "+std::string(key);
				return res;
			}
			if(opt->takesValue){
				if(val.empty()){
					if(i+1>=args.size()){
						res.ok=false;
						res.err="missing value for option: "+std::string(key);
						return res;
					}
					val=args[++i];
				}
				opt->act(val);
			}else{
				opt->flag();
			}
			continue;
		}
		if(pi>=pos_.size()){
			res.ok=false;
			res.err="unexpected positional argument: "+std::string(arg);
			return res;
		}
		pos_[pi++].act(arg);
	}
	for(;pi<pos_.size();pi++){
		if(pos_[pi].req){
			res.ok=false;
			res.err="missing positional argument: "+pos_[pi].name;
			return res;
		}
	}
	return res;
}

auto ArgParser::helpText() const -> std::string{
	std::ostringstream out;
	out<<"Usage: "<<prog_;
	for(const Pos&pos : pos_){
		out<<' '<<(pos.req?'<':'[')<<pos.name<<(pos.req?'>':']');
	}
	out<<"\n\n"<<sum_<<"\n";
	if(!det_.empty())
		out<<"\n"<<det_<<"\n";
	if(!opts_.empty()){
		out<<"\nOptions:\n";
		std::size_t w=0;
		for(const auto&opt : opts_){
			std::ostringstream names;
			for(std::size_t i=0;i<opt.names.size();i++){
				if(i)
					names<<", ";
				names<<opt.names[i];
				if(opt.takesValue)
					names<<' '<<opt.meta;
			}
			w=std::max(w,names.str().size());
		}
		w=std::max<std::size_t>(w,9);
		for(const auto&opt : opts_){
			std::ostringstream names;
			for(std::size_t i=0;i<opt.names.size();i++){
				if(i)
					names<<", ";
				names<<opt.names[i];
				if(opt.takesValue)
					names<<' '<<opt.meta;
			}
			out<<"  "<<std::left<<std::setw((int)w)<<names.str()<<"  "<<opt.help
			   <<"\n";
		}
		out<<"  "<<std::left<<std::setw((int)w)<<"-h, --help"
		   <<"  show this help message\n";
	}
	if(!pos_.empty()){
		out<<"\nPositional:\n";
		std::size_t w=0;
		for(const auto&pos : pos_)
			w=std::max(w,pos.name.size());
		for(const auto&pos : pos_)
			out<<"  "<<std::left<<std::setw((int)w)<<pos.name<<"  "<<pos.help
			   <<"\n";
	}
	if(!epi_.empty())
		out<<"\n"<<epi_<<"\n";
	return out.str();
}

void App::add(std::string path,std::string brief,Run run,Help help){
	Cmd cmd{};
	cmd.path=std::move(path);
	cmd.toks=splitPath(cmd.path);
	cmd.brief=std::move(brief);
	cmd.run=std::move(run);
	cmd.help=std::move(help);
	cmds_.push_back(std::move(cmd));
}

auto App::find(Args args,int*used) const -> const Cmd*{
	const Cmd*best=nullptr;
	int bestUsed=0;
	for(const auto&cmd : cmds_){
		if((int)cmd.toks.size()>(int)args.size())
			continue;
		bool ok=true;
		for(std::size_t i=0;i<cmd.toks.size();i++){
			if(cmd.toks[i]!=args[i]){
				ok=false;
				break;
			}
		}
		if(ok&&(int)cmd.toks.size()>bestUsed){
			best=&cmd;
			bestUsed=(int)cmd.toks.size();
		}
	}
	if(used)
		*used=bestUsed;
	return best;
}

auto App::find(std::string_view path) const -> const Cmd*{
	const auto toks=splitPath(path);
	if(toks.empty())
		return nullptr;
	for(const auto&cmd : cmds_){
		if(cmd.toks==toks)
			return &cmd;
	}
	return nullptr;
}

auto App::show(std::string_view path) const -> int{
	if(path.empty()){
		std::cout<<"Usage: cubiomes_query <command> [options]\n\n";
		std::cout<<"Modern query CLI for cubiomes. Use 'cubiomes_query help <command>' "
					"for detailed help.\n\n";
		std::string lastGroup;
		auto cmds=cmds_;
		std::sort(cmds.begin(),cmds.end(),[](const Cmd&a,const Cmd&b){
			return a.path<b.path;
		});
		for(const auto&cmd : cmds){
			const std::string group=cmd.toks.empty()?std::string{}:cmd.toks.front();
			if(group!=lastGroup){
				if(!lastGroup.empty())
					std::cout<<"\n";
				std::cout<<group<<":\n";
				lastGroup=group;
			}
			std::cout<<"  "<<std::left<<std::setw(26)<<cmd.path<<" "<<cmd.brief<<"\n";
		}
		return 0;
	}
	const Cmd*cmd=find(path);
	if(cmd==nullptr){
		std::cerr<<"unknown command: "<<path<<"\n";
		return 1;
	}
	std::cout<<cmd->help();
	return 0;
}

auto App::run(int argc,char**argv) const -> int{
	std::vector<std::string_view> args;
	args.reserve(argc>1?(std::size_t)argc-1:0);
	for(int i=1;i<argc;i++)
		args.emplace_back(argv[i]);

	if(args.empty())
		return show();
	if(args[0]=="help"){
		if(args.size()==1)
			return show();
		std::ostringstream path;
		for(std::size_t i=1;i<args.size();i++){
			if(i>1)
				path<<' ';
			path<<args[i];
		}
		return show(path.str());
	}

	int used=0;
	const Cmd*cmd=find(args,&used);
	if(cmd==nullptr){
		std::cerr<<"unknown command\n\n";
		return show();
	}
	return cmd->run(Args(args.data()+used,args.size()-used));
}

} 
