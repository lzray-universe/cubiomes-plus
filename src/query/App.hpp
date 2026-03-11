#pragma once

#include <functional>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace query{

using Args=std::span<const std::string_view>;

struct ParseResult{
	bool ok=true;
	bool help=false;
	std::string err;
};

class ArgParser{
public:
	using Act=std::function<void(std::string_view)>;
	using Flag=std::function<void()>;

	ArgParser(std::string prog,std::string sum,std::string det={},
			  std::string epi={});
	void flag(std::initializer_list<std::string_view> names,std::string help,
			  Flag fn);
	void opt(std::initializer_list<std::string_view> names,std::string meta,
			 std::string help,Act fn);
	void pos(std::string name,std::string help,Act fn,bool req=true);
	auto parse(Args args) -> ParseResult;
	auto helpText() const -> std::string;

private:
	struct Opt{
		std::vector<std::string> names;
		std::string meta;
		std::string help;
		bool takesValue=false;
		Act act;
		Flag flag;
	};
	struct Pos{
		std::string name;
		std::string help;
		bool req=true;
		Act act;
	};

	std::string prog_;
	std::string sum_;
	std::string det_;
	std::string epi_;
	std::vector<Opt> opts_;
	std::vector<Pos> pos_;

	auto findOpt(std::string_view name) -> Opt*;
	auto findOpt(std::string_view name) const -> const Opt*;
};

class App{
public:
	using Run=std::function<int(Args)>;
	using Help=std::function<std::string()>;

	void add(std::string path,std::string brief,Run run,Help help);
	auto run(int argc,char**argv) const -> int;
	auto show(std::string_view path={}) const -> int;

private:
	struct Cmd{
		std::string path;
		std::vector<std::string> toks;
		std::string brief;
		Run run;
		Help help;
	};

	std::vector<Cmd> cmds_;

	auto find(Args args,int*used=nullptr) const -> const Cmd*;
	auto find(std::string_view path) const -> const Cmd*;
};

void addCommands(App&app);

} 
