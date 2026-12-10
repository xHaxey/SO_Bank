#include <iostream>
#include <sstream>
#include <errno.h>
#include <string.h>
#include <string>
#include <vector>

class Error
{
public:
    Error(std::string msg, std::string type, int severity) : m_msg(msg), m_type(type), m_severity(severity) {};

    std::string GetMessage()
    {
        return m_msg;
    }

    std::string GetType()
    {
        return m_type;
    }

    std::string GetError()
    {
        return "[" + m_type + "]: " + m_msg;
    }

private:
    std::string m_msg;
    std::string m_type;
    int m_severity;
};

class ErrorHandler
{
public:
    ErrorHandler() {};

    void AddErrno(std::string type, int severity)
    {
        std::string error = strerror(errno);
        m_errors.push_back(Error(error, type, severity));
    }

    void AddError(std::string message, std::string type, int severity)
    {
        m_errors.push_back(Error(message, type, severity));
    }

    bool HasErrors()
    {
        return m_errors.size() > 0;
    }

    void PrintErrors()
    {
        for (auto& error : m_errors)
        {
            std::cout << error.GetError() << std::endl;
        }
    }

private:
    std::vector<Error> m_errors;

};