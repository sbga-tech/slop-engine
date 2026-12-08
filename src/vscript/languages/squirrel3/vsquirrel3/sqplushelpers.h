 //========== Copyright © 2008, Valve Corporation, All rights reserved. ========
/*! \file
	\brief Contains helper classes cribbed from sqplus. 
	
	\copyright Free license:
	 Created by John Schultz 9/05/05, major update 10/05/05.
	 Template function call design from LuaPlusCD by Joshua C. Jensen, 
	 inspired by luabind which was inspired by boost::python.
	 Const argument, const member functions, and Mac OS-X changes by Simon Michelmore.
	 DECLARE_INSTANCE_TYPE_NAME changes by Ben (Project5) from http://www.squirrel-lang.org/forums/.
	 Added Kamaitati's changes 5/28/06.
	 Free for any use.
*/
//=============================================================================


#ifndef SQPLUSHELPERS_H
#define SQPLUSHELPERS_H

#if defined( _WIN32 )
#pragma once
#endif

//-----------------------------------------------------------------------------
// Stub out unwanted features
//-----------------------------------------------------------------------------
extern "C" 
{
SQRESULT sqstd_register_iolib(HSQUIRRELVM);
SQRESULT sqstd_loadfile(HSQUIRRELVM,const SQChar *,SQBool);
}


#ifndef _WINDEF_
typedef int BOOL;
typedef int INT;
typedef float FLOAT;
#undef TRUE
#undef FALSE
#define TRUE 1
#define FALSE 0
#endif

#if 1
#define SQ_CALL_RAISE_ERROR SQTrue
#else
#define SQ_CALL_RAISE_ERROR SQFalse
#endif

// we appear to have a header but no definitions for this?!
#ifdef SQPLUS_USE_SQUIRRELOBJECT
class SquirrelObject
{
	friend class SquirrelVM;
public:
	SquirrelObject();
	virtual ~SquirrelObject();
	SquirrelObject(const SquirrelObject & o);
	SquirrelObject(HSQOBJECT o);
	template <typename _ty>
	SquirrelObject(const _ty & val) { sq_resetobject(&_o); Set((_ty &)val); } // Cast away const to avoid compiler SqPlus::Push() match issue.
	template <typename _ty>
	SquirrelObject(_ty & val) { sq_resetobject(&_o); Set(val); }
	template <typename _ty>
	SquirrelObject(_ty * val) { sq_resetobject(&_o); SetByValue(val); } // Set() would also be OK here. SetByValue() to save potential compiler overhead.
	SquirrelObject & operator =(const SquirrelObject &o);
	SquirrelObject & operator =(int n);
	void AttachToStackObject(int idx);
	void Reset(void); // Release (any) reference and reset _o.
	SquirrelObject Clone();
	BOOL SetValue(const SquirrelObject &key,const SquirrelObject &val);

	BOOL SetValue(SQInteger key,const SquirrelObject &val);
	BOOL SetValue(INT key,bool b); // Compiler treats SQBool as INT.
	BOOL SetValue(INT key,INT n);
	BOOL SetValue(INT key,FLOAT f);
	BOOL SetValue(INT key,const SQChar *s);

	BOOL SetValue(const SQChar *key,const SquirrelObject &val);
	BOOL SetValue(const SQChar *key,bool b);
	BOOL SetValue(const SQChar *key,INT n);
	BOOL SetValue(const SQChar *key,FLOAT f);
	BOOL SetValue(const SQChar *key,const SQChar *s);

	BOOL SetUserPointer(const SQChar * key,SQUserPointer up);
	SQUserPointer GetUserPointer(const SQChar * key);
	BOOL SetUserPointer(INT key,SQUserPointer up);
	SQUserPointer GetUserPointer(INT key);

	BOOL NewUserData(const SQChar * key,INT size,SQUserPointer * typetag=0);
	BOOL GetUserData(const SQChar * key,SQUserPointer * data,SQUserPointer * typetag=0);
	BOOL RawGetUserData(const SQChar * key,SQUserPointer * data,SQUserPointer * typetag=0);

	// === BEGIN Arrays ===

	BOOL ArrayResize(INT newSize);
	BOOL ArrayExtend(INT amount);
	BOOL ArrayReverse(void);
	SquirrelObject ArrayPop(SQBool returnPoppedVal=SQTrue);

	void ArrayAppend(const SquirrelObject &o);

	template<typename T>
	BOOL ArrayAppend(T item);

	// === END Arrays ===

	BOOL SetInstanceUP(SQUserPointer up);
	BOOL IsNull() const;
	int IsNumeric() const;
	int Len() const;
	BOOL SetDelegate(SquirrelObject &obj);
	SquirrelObject GetDelegate();
	const SQChar* ToString();
	bool ToBool();
	SQInteger ToInteger();
	SQFloat ToFloat();
	SQUserPointer GetInstanceUP(SQUserPointer tag) const;
	SquirrelObject GetValue(const SQChar *key) const;
	BOOL Exists(const SQChar *key) const;
	FLOAT GetFloat(const SQChar *key) const;
	INT GetInt(const SQChar *key) const;
	const SQChar *GetString(const SQChar *key) const;
	bool GetBool(const SQChar *key) const;
	SquirrelObject GetValue(INT key) const;
	FLOAT GetFloat(INT key) const;
	INT GetInt(INT key) const;
	const SQChar *GetString(INT key) const;
	bool GetBool(INT key) const;
	SquirrelObject GetAttributes(const SQChar *key = NULL);
	SQObjectType GetType();
	HSQOBJECT & GetObjectHandle(){return _o;}
	BOOL BeginIteration();
	BOOL Next(SquirrelObject &key,SquirrelObject &value);
	void EndIteration();

	BOOL GetTypeTag(SQUserPointer * typeTag);

	/// Get the type name of item/object through string key in a table or class. Returns NULL if the type name is not set (not an SqPlus registered type).
	const SQChar * GetTypeName(const SQChar * key);
	/// Get the type name of item/object through INT key in a table or class. Returns NULL if the type name is not set (not an SqPlus registered type).
	const SQChar * GetTypeName(INT key);
	/// Get the type name of this object, else return NULL if not an SqPlus registered type.
	const SQChar * GetTypeName(void);

	// === BEGIN code suggestion from the Wiki ===
	/// Get any bound type from this SquirrelObject. Note that Squirrel's handling of references and pointers still holds here.
	template<typename _ty>
	inline _ty Get(void) {
		sq_pushobject(SquirrelVM::_VM,GetObjectHandle());
		_ty val = SqPlus::Get(SqPlus::TypeWrapper<_ty>(),SquirrelVM::_VM,-1);
		sq_poptop(SquirrelVM::_VM);
		return val;
	}

	/// Set any bound type to this SquirrelObject. Note that Squirrel's handling of references and pointers still holds here.
	template<typename _ty>
	inline SquirrelObject SetByValue(_ty val) { // classes/structs should be passed by ref (below) to avoid an extra copy.
		SqPlus::Push(SquirrelVM::_VM,val);
		AttachToStackObject(-1);
		sq_poptop(SquirrelVM::_VM);
		return *this;
	}

	// Set any bound type to this SquirrelObject. Note that Squirrel's handling of references and pointers still holds here.
	template<typename _ty>
	inline SquirrelObject Set(_ty & val) {
		SqPlus::Push(SquirrelVM::_VM,val);
		AttachToStackObject(-1);
		sq_poptop(SquirrelVM::_VM);
		return *this;
	}

	// === END code suggestion from the Wiki ===

private:
	BOOL GetSlot(const SQChar *name) const;
	BOOL RawGetSlot(const SQChar *name) const;
	BOOL GetSlot(INT key) const;
	HSQOBJECT _o;
};
#endif

SQInteger Vector2DRelease( SQUserPointer p, SQInteger size );
SQInteger VectorRelease( SQUserPointer p, SQInteger size );
SQInteger Vector4DRelease( SQUserPointer p, SQInteger size );
SQInteger QuatRelease( SQUserPointer p, SQInteger size );
SQInteger QAngleRelease( SQUserPointer p, SQInteger size );

struct StackHandler 
{
	StackHandler(HSQUIRRELVM v) {
		_top = sq_gettop(v);
		this->v = v;
	}
	SQFloat GetFloat(int idx) {
		SQFloat x = 0.0f;
		if(idx > 0 && idx <= _top) {
			sq_getfloat(v,idx,&x);
		}
		return x;
	}
	SQEHandle GetEHandle(int idx) {
		SQEHandle h = { INVALID_EHANDLE_INDEX };
		if(idx > 0 && idx <= _top) {
			sq_getehandle(v,idx,&h);
		}
		return h;
	}
	SQUtlStringToken GetUtlStringToken(int idx) 
	{
		SQUtlStringToken h = { 0 };
		if(idx > 0 && idx <= _top) 
		{
			sq_getutlstringtoken(v,idx,&h);
		}
		return h;
	}
	SQInteger GetInt(int idx) {
		SQInteger x = 0;
		if(idx > 0 && idx <= _top) {
			sq_getinteger(v,idx,&x);
		}
		return x;
	}
	HSQOBJECT GetObjectHandle(int idx) {
		HSQOBJECT x;
		if(idx > 0 && idx <= _top) {
			sq_resetobject(&x);
			sq_getstackobj(v,idx,&x);
		}
		else
		{
			x._type = OT_NULL;
			x._unVal.pUserPointer = 0;
		}
		return x;
	}
	const SQChar *GetString(int idx)
	{
		const SQChar *x = NULL;
		if(idx > 0 && idx <= _top) {
			sq_getstring(v,idx,&x);
		}
		return x;
	}
	SQUserPointer GetUserPointer(int idx)
	{
		SQUserPointer x = 0;
		if(idx > 0 && idx <= _top) {
			sq_getuserpointer(v,idx,&x);
		}
		return x;
	}
	SQUserPointer GetInstanceUp(int idx,SQUserPointer tag)
	{
		SQUserPointer self;
		if(SQ_FAILED(sq_getinstanceup(v,idx,(SQUserPointer*)&self,tag)))
			return NULL;
		return self;
	}
	SQUserPointer GetUserData(int idx,SQUserPointer tag=0)
	{
		SQUserPointer otag;
		SQUserPointer up;
		if(idx > 0 && idx <= _top) {
			if(SQ_SUCCEEDED(sq_getuserdata(v,idx,&up,&otag))) {
				if(tag == otag)
					return up;
			}
		}
		return NULL;
	}
	bool GetBool(int idx)
	{
		SQBool ret;
		if(idx > 0 && idx <= _top) {
			if(SQ_SUCCEEDED(sq_getbool(v,idx,&ret)))
				return !!ret;
		}
		return false;
	}
	int GetType(int idx)
	{
		if(idx > 0 && idx <= _top) {
			return sq_gettype(v,idx);
		}
		return -1;
	}

	int GetParamCount() {
		return _top;
	}
	int Return(const SQChar *s)
	{
		sq_pushstring(v,s,-1);
		return 1;
	}
	int Return(FLOAT f)
	{
		sq_pushfloat(v,f);
		return 1;
	}
	int Return(SQEHandle h)
	{
		sq_pushehandle(v,h);
		return 1;
	}
	int Return(SQUtlStringToken h)
	{
		sq_pushutlstringtoken(v,h);
		return 1;
	}
	int Return(INT i)
	{
		sq_pushinteger(v,i);
		return 1;
	}
	int Return(bool b)
	{
		sq_pushbool(v,b);
		return 1;
	}
	int Return( Vector *pVector )
	{
		sq_pushroottable( v );
		sq_pushstring( v, _SC("Vector"), -1 );
		sq_get( v, -2 );
		sq_remove( v, -2 );

		sq_createinstance( v, -1 );
		sq_setinstanceup( v, -1, (SQUserPointer)pVector );
		sq_setreleasehook( v, -1, &VectorRelease );
		sq_remove( v, -2 );
		return 1;
	}
	int Return( Vector2D *pVector )
	{
		sq_pushroottable( v );
		sq_pushstring( v, _SC("Vector2D"), -1 );
		sq_get( v, -2 );
		sq_remove( v, -2 );

		sq_createinstance( v, -1 );
		sq_setinstanceup( v, -1, (SQUserPointer)pVector );
		sq_setreleasehook( v, -1, &Vector2DRelease );
		sq_remove( v, -2 );
		return 1;
	}
#ifdef TODO_SQUIRREL3_PORT
	int Return( Vector4D *pVector )
	{
		sq_pushroottable( v );
		sq_pushstring( v, _SC("Vector4D"), -1 );
		sq_get( v, -2 );
		sq_remove( v, -2 );

		sq_createinstance( v, -1 );
		sq_setinstanceup( v, -1, (SQUserPointer)pVector );
		sq_setreleasehook( v, -1, &Vector4DRelease );
		sq_remove( v, -2 );
		return 1;
	}
 #endif
	int Return( Quaternion *pQuat )
	{
		sq_pushroottable( v );
		sq_pushstring( v, _SC("Quaternion"), -1 );
		sq_get( v, -2 );
		sq_remove( v, -2 );

		sq_createinstance( v, -1 );
		sq_setinstanceup( v, -1, (SQUserPointer)pQuat );
		sq_setreleasehook( v, -1, &QuatRelease );
		sq_remove( v, -2 );
		return 1;
	}
	int Return( QAngle *pQAngle )
	{
		sq_pushroottable( v );
		sq_pushstring( v, _SC("QAngle"), -1 );
		sq_get( v, -2 );
		sq_remove( v, -2 );

		sq_createinstance( v, -1 );
		sq_setinstanceup( v, -1, (SQUserPointer)pQAngle );
		sq_setreleasehook( v, -1, &QAngleRelease );
		sq_remove( v, -2 );
		return 1;
	}
	int Return(SQUserPointer p) 
	{
		sq_pushuserpointer(v,p);
		return 1;
	}
#ifdef SQPLUS_USE_SQUIRRELOBJECT 
	int Return(SquirrelObject &o)
	{
		sq_pushobject(v,o.GetObjectHandle());
		return 1;
	}
#endif
	int Return() { return 0; }
	int ThrowError(const SQChar *error) {
		return sq_throwerror(v,error);
	}
	HSQUIRRELVM GetVMPtr() { return v; }
private:
	int _top;
	HSQUIRRELVM v;
};

//-------------------------------------------------------------------------

extern const char *FieldTypeToString( int type );

extern const char *SQTypeToString( SQObjectType sqType );

#endif