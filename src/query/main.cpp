#include "App.hpp"

int main(int argc,char**argv){
	query::App app;
	query::addCommands(app);
	return app.run(argc,argv);
}
