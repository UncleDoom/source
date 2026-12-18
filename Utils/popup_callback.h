#ifndef POPUP_CALLBACK_CLASS
	#define POPUP_CALLBACK_CLASS

	#include "sgp.h"	

// MSVC converted function pointers to void* implicitly; ISO C++ (clang) does not.
struct popupFnPtr {
	void *p;
	popupFnPtr(void *q) : p(q) {}
	template<class R, class... A> popupFnPtr(R (*f)(A...)) : p(reinterpret_cast<void *>(f)) {}
};
	class popupCallback;

	template <typename R, typename P1>	class popupCallbackFunction;
	template <typename R, typename P1, typename P2>	class popupCallbackFunction2;

	class popupCallback{
	public:
		popupCallback(void){}
		virtual ~popupCallback(void){} // fix (JA2 macOS port): virtual, because instances are deleted through this base class; clang compiles such a delete of an abstract class with a non-virtual destructor into a trap

		virtual void bind(popupFnPtr newFun) = 0;
		virtual bool call(void) = 0;
	};

// returns something, takes three parameters

	template<typename R,typename P1,typename P2,typename P3>
	class popupCallbackFunction3: public popupCallback{
	protected:
		R (*fun)(P1,P2,P3);
		P1 param_1;
		P2 param_2;
		P3 param_3;
	public:
		popupCallbackFunction3(void);
		popupCallbackFunction3(popupFnPtr newFun, P1 param, P2 param2, P3 param3);
		virtual void bind(popupFnPtr newFun);
		virtual bool call(void);	
	};

	template<typename R,typename P1,typename P2,typename P3>
	popupCallbackFunction3<R,P1,P2,P3>::popupCallbackFunction3(void){
		this->fun = 0;
		this->param_1 = P1();
		this->param_2 = P2();
		this->param_3 = P3();
	};

	template<typename R,typename P1,typename P2,typename P3>
	popupCallbackFunction3<R,P1,P2,P3>::popupCallbackFunction3(popupFnPtr newFun, P1 param, P2 param2, P3 param3){
		this->fun = reinterpret_cast<R(*)(P1,P2,P3)>(newFun.p);
		this->param_1 = param;
		this->param_2 = param2;
		this->param_3 = param3;
	};

	template<typename R,typename P1,typename P2,typename P3>
	void popupCallbackFunction3<R,P1,P2,P3>::bind(popupFnPtr newFun){
			this->fun = reinterpret_cast<R(*)(P1,P2,P3)>(newFun.p);
	};

	template<typename R,typename P1,typename P2,typename P3>
	bool popupCallbackFunction3<R,P1,P2,P3>::call(void){
		return (bool)(this->fun)(this->param_1,this->param_2,this->param_3);
	};

	// three params, no return val

	template<typename P1,typename P2,typename P3>
	class popupCallbackFunction3<void,P1,P2,P3>: public popupCallback{
	protected:
		void (*fun)(P1,P2,P3);
		P1 param_1;
		P2 param_2;
		P3 param_3;
	public:
		popupCallbackFunction3(void);
		popupCallbackFunction3(popupFnPtr newFun, P1 param, P2 param2, P3 param3);
		virtual void bind(popupFnPtr newFun);
		virtual bool call(void);	
	};

	template<typename P1,typename P2,typename P3>
	popupCallbackFunction3<void,P1,P2,P3>::popupCallbackFunction3(void){
		this->fun = 0;
		this->param_1 = P1();
		this->param_2 = P2();
		this->param_3 = P3();
	};

	template<typename P1,typename P2,typename P3>
	popupCallbackFunction3<void,P1,P2,P3>::popupCallbackFunction3(popupFnPtr newFun, P1 param, P2 param2, P3 param3){
		this->fun = reinterpret_cast<void(*)(P1,P2,P3)>(newFun.p);
		this->param_1 = param;
		this->param_2 = param2;
		this->param_3 = param3;
	};

	template<typename P1,typename P2,typename P3>
	void popupCallbackFunction3<void,P1,P2,P3>::bind(popupFnPtr newFun){
		this->fun = reinterpret_cast<void(*)(P1,P2,P3)>(newFun.p);
	};

	template<typename P1,typename P2,typename P3>
	bool popupCallbackFunction3<void,P1,P2,P3>::call(void){
		(this->fun)(this->param_1,this->param_2,this->param_3);
		return 1;
	};

// returns something, takes two parameters

	template<typename R,typename P1,typename P2>
	class popupCallbackFunction2: public popupCallback{
	protected:
		R (*fun)(P1,P2);
		P1 param_1;
		P2 param_2;
	public:
		popupCallbackFunction2(void);
		popupCallbackFunction2(popupFnPtr newFun, P1 param, P2 param2);
		virtual void bind(popupFnPtr newFun);
		virtual bool call(void);	
	};

	template<typename R,typename P1,typename P2>
	popupCallbackFunction2<R,P1,P2>::popupCallbackFunction2(void){
			this->fun = 0;
			this->param_1 = P1();
			this->param_2 = P2();
	};

	template<typename R,typename P1,typename P2>
	popupCallbackFunction2<R,P1,P2>::popupCallbackFunction2(popupFnPtr newFun, P1 param, P2 param2){
			this->fun = reinterpret_cast<R(*)(P1,P2)>(newFun.p);
			this->param_1 = param;
			this->param_2 = param2;
	};

	template<typename R,typename P1,typename P2>
	void popupCallbackFunction2<R,P1,P2>::bind(popupFnPtr newFun){
			this->fun = reinterpret_cast<R(*)(P1,P2)>(newFun.p);
	};

	template<typename R,typename P1,typename P2>
	bool popupCallbackFunction2<R,P1,P2>::call(void){
		return (bool)(this->fun)(this->param_1,this->param_2);
	};

	// two params, no return val

	template<typename P1,typename P2>
	class popupCallbackFunction2<void, P1,P2>: public popupCallback{
	protected:
		void (*fun)(P1,P2);
		P1 param_1;
		P2 param_2;
	public:
		popupCallbackFunction2(void);
		popupCallbackFunction2(popupFnPtr newFun, P1 param, P2 param2);
		virtual void bind(popupFnPtr newFun);
		virtual bool call(void);	
	};

	template<typename P1,typename P2>
	popupCallbackFunction2<void,P1,P2>::popupCallbackFunction2(void){
			this->fun = 0;
			this->param_1 = P1();
			this->param_2 = P2();
	};

	template<typename P1,typename P2>
	popupCallbackFunction2<void,P1,P2>::popupCallbackFunction2(popupFnPtr newFun, P1 param, P2 param2){
			this->fun = reinterpret_cast<void(*)(P1,P2)>(newFun.p);
			this->param_1 = param;
			this->param_2 = param2;
	};

	template<typename P1,typename P2>
	void popupCallbackFunction2<void,P1,P2>::bind(popupFnPtr newFun){
			this->fun = reinterpret_cast<void(*)(P1,P2)>(newFun.p);
	};

	template<typename P1,typename P2>
	bool popupCallbackFunction2<void,P1,P2>::call(void){
		(this->fun)(this->param_1,this->param_2);
		return 1;
	};

// returns something, takes one parameter

	template <typename R, typename P1>
	class popupCallbackFunction : public popupCallback{
	protected:
		R (*fun)(P1);
		P1 param_1;
	public:
		popupCallbackFunction(void);
		popupCallbackFunction(popupFnPtr newFun, P1 param);
		virtual void bind(popupFnPtr newFun);
		virtual bool call(void);	
	};

	template<typename R,typename P1>
	popupCallbackFunction<R,P1>::popupCallbackFunction(void){
			this->fun = 0;
			this->param_1 = P1();
	};

	template<typename R,typename P1>
	popupCallbackFunction<R,P1>::popupCallbackFunction(popupFnPtr newFun, P1 param){
			this->fun = reinterpret_cast<R(*)(P1)>(newFun.p);
			this->param_1 = param;
	};

	template<typename R,typename P1>
	void popupCallbackFunction<R,P1>::bind(popupFnPtr newFun){
			this->fun = reinterpret_cast<R(*)(P1)>(newFun.p);
	};

	template<typename R,typename P1>
	bool popupCallbackFunction<R,P1>::call(void){
		return (bool)(this->fun)(this->param_1);
	}

	// no return type, one parameter
	template <typename P1>
	class popupCallbackFunction<void, P1> : public popupCallback{
	protected:
		void (*fun)(P1);
		P1 param_1;
	public:
		popupCallbackFunction(void);
		popupCallbackFunction(popupFnPtr newFun, P1 param);
		virtual void bind(popupFnPtr newFun);
		virtual bool call(void);	
	};

	template<typename P1>
	popupCallbackFunction<void,P1>::popupCallbackFunction(void){
			this->fun = 0;
			this->param_1 = P1();
	};

	template<typename P1>
	popupCallbackFunction<void,P1>::popupCallbackFunction(popupFnPtr newFun, P1 param){
			this->fun = reinterpret_cast<void(*)(P1)>(newFun.p);
			this->param_1 = param;
	};

	template<typename P1>
	void popupCallbackFunction<void,P1>::bind(popupFnPtr newFun){
			this->fun = reinterpret_cast<void(*)(P1)>(newFun.p);
	};


	template<typename P1>
	bool popupCallbackFunction<void,P1>::call(void){
		try { 
			(this->fun)(this->param_1);
		} catch (...) {
			return false;
		}
		return true;
	}

	// returns something, no parameter
	template <typename R>
	class popupCallbackFunction<R, void> : public popupCallback{
	protected:
		R (*fun)(void);
	public:
		popupCallbackFunction(void);
		popupCallbackFunction(popupFnPtr newFun);
		virtual void bind(popupFnPtr newFun);
		virtual bool call(void);	
	};

	template<typename R>
	popupCallbackFunction<R,void>::popupCallbackFunction(void){
			this->fun = 0;
	};

	template<typename R>
	popupCallbackFunction<R,void>::popupCallbackFunction(popupFnPtr newFun){
			this->fun = reinterpret_cast<R(*)(void)>(newFun.p);
	};

	template<typename R>
	void popupCallbackFunction<R,void>::bind(popupFnPtr newFun){
			this->fun = reinterpret_cast<R(*)(void)>(newFun.p);
	};

	template<typename R>
	bool popupCallbackFunction<R,void>::call(void){
		return (bool)(this->fun)();
	}


	//template<>
	//bool popupCallbackFunction<bool,void>::call(void){
	//	return (this->fun)();
	//}

	// no parameters/return types
	template <>
	class popupCallbackFunction<void, void> : public popupCallback{
	protected:
		void (*fun)(void);
	public:
		popupCallbackFunction(void){
			this->fun = 0;
		};
		popupCallbackFunction(popupFnPtr newFun){
			this->fun = reinterpret_cast<void(*)(void)>(newFun.p);
		};
		virtual void bind(popupFnPtr newFun){
			this->fun = reinterpret_cast<void(*)(void)>(newFun.p);
		};
		virtual bool call(void){
			try { 
				(this->fun)();
			} catch (...) {
				return false;
			}
			return true;
		};	
	};

	class popupCallbackLua : public popupCallback{
	protected:
		CHAR16 * functionName;
	public:
		popupCallbackLua(void);
		popupCallbackLua(CHAR16 * newFunctionName){
			this->functionName = newFunctionName;
		};
		virtual void bind(popupFnPtr newFun){
			this->functionName = static_cast< CHAR16* >(newFun.p);
		};
		virtual bool call(void){
			return true;
		};	
	};

#endif
