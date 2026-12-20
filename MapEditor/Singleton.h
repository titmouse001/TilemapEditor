#ifndef Singleton_H
#define Singleton_H

//Example use: 
//	Manager& rMan ( Singleton<WiiManager>::GetInstanceByRef() );

template <class _template>
class Singleton : private _template
{
private:
    Singleton() {}
public:
    static _template& GetInstanceByRef()
    {
        static _template inst;
        return inst;
    }
    static _template* GetInstanceByPtr()
    {
        _template& inst = GetInstanceByRef();
        return &inst;
    }
};

// This class will prevent assignment or copying of singletons.
// example: 
//	class WiiManager : private SingletonClient { ... }

class SingletonClient
{
private:
    SingletonClient( const SingletonClient& sc ) { } // never called.
    SingletonClient operator=( const SingletonClient& sc ) {  return *this; }  // Never called
public:
    SingletonClient() {}
};


#endif 

