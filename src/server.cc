#include "server.h"
#include "session.h"
#include "Dispatcher.h"
#include <boost/bind.hpp>

server::server(boost::asio::io_service& io_service, short port, std::shared_ptr<const Dispatcher> dispatcher)
: io_service_(io_service),
    acceptor_(io_service, tcp::endpoint(tcp::v4(), port)),
    dispatcher_(std::move(dispatcher))
{
    start_accept();
}

void server::start_accept()
{
    session* new_session = new session(io_service_, dispatcher_);
    acceptor_.async_accept(new_session->socket(),
        boost::bind(&server::handle_accept, this, new_session,
            boost::asio::placeholders::error));
}

void server::handle_accept(session* new_session,
    const boost::system::error_code& error)
{
    if (!error)
    {
        new_session->start();
    }
    else
    {
        delete new_session;
    }

    start_accept();
}