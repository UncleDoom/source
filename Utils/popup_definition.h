#ifndef POPUP_DEFINITION
	#define POPUP_DEFINITION

#include "sgp.h"	
#include "popup_class.h"
#include "popup_callback.h"

namespace popupGenerators{

	enum{
	dummy = 1,
	addArmor,
	addLBE,
	addWeapons,
	addWeaponGroups,
	addGrenades,
	addBombs,
	addFaceGear,
	addAmmo,
	addRifleGrenades,
	addRocketAmmo,
	addMisc,
	addKits
	};

};

class popupDef;
class popupDefContent;

class popupDefOption;
class popupDefSubPopupOption;
class popupDefContentGenerator;

class popupDef{
public:
	popupDef();
	~popupDef();

	BOOL applyToBox(POPUP* popup);

	BOOL addOption(std::wstring* name, UINT16 callbackId, UINT16 availId);

	popupDef * addSubPopup(std::wstring* name);
	BOOL addSubPopup(popupDefSubPopupOption* sub);

	BOOL addGenerator(UINT16 id);
protected:
	std::vector<popupDefContent*> content;
};

class popupDefContent{
public:
	popupDefContent();
	virtual ~popupDefContent(); // fix (JA2 macOS port): virtual, because instances are deleted through this base class; clang compiles such a delete of an abstract class with a non-virtual destructor into a trap
	
	virtual BOOL addToBox(POPUP * popup) = 0;

};

class popupDefOption : public popupDefContent{
public:
	popupDefOption() : name( new std::wstring(L"Unnamed Option") ), callbackId(0), availId(0){};
	popupDefOption( std::wstring* name, UINT16 callbackId, UINT16 availId ) : name( name ), callbackId(callbackId), availId(availId){};

	~popupDefOption(){ delete this->name; };

	BOOL addToBox(POPUP * popup);

protected:
	std::wstring* name;
	UINT16 callbackId;
	UINT16 availId;

};

class popupDefSubPopupOption : public popupDefContent{
public:
	popupDefSubPopupOption() : name( new std::wstring(L"Unnamed Submenu") ){ this->content = new popupDef(); };
	popupDefSubPopupOption( std::wstring* name ) : name( name ){ this->content = new popupDef(); };

	~popupDefSubPopupOption(){ delete this->name; delete this->content; };

	BOOL addToBox(POPUP * popup);
	void rename( std::wstring* name ){
		delete this->name;	// lets just hope nothing else was using this string. TODO: use smart pointer
		this->name = name;
	};
	popupDef * getSubDef(){ return this->content; };

protected:
	std::wstring* name;
	popupDef * content;
};

class popupDefContentGenerator: public popupDefContent{
public:
	popupDefContentGenerator() : generatorId(0){};
	popupDefContentGenerator( UINT16 generatorId ) : generatorId( generatorId ){};

	~popupDefContentGenerator(){} // fix (JA2 macOS port): defined here as the .cpp says; it was only declared, which links once ~popupDefContent is virtual

	BOOL addToBox(POPUP * popup);

protected:	
	UINT16 generatorId;
};

#endif
