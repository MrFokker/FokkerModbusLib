#ifndef FOKKER_MODBUS_CLIENT_TEST_HELPERS_H_
#define FOKKER_MODBUS_CLIENT_TEST_HELPERS_H_

#include "modbus_client_interface.h"
#include "modbus_port_mock.h"

#include <algorithm>
#include <cstdint>
#include <gtest/gtest.h>
#include <vector>

using ::testing::_;
using ::testing::DoAll;
using ::testing::Return;
using ::testing::SaveArg;

// Drives the client's async Transmit/Receive callbacks from unit tests.
class ClientExchangeHelper
{
  public:
    ModbusPortInterface::TransmitCallback m_txCallback{};
    ModbusPortInterface::ReceiveCallback  m_rxCallback{};
    etl::array_view<uint8_t>              m_rxBuffer{};

    bool                          m_callbackCalled = false;
    ModbusClientInterface::Result m_lastResult     = ModbusClientInterface::Result::NO_ERROR;

    void OnDone(ModbusClientInterface::Result result)
    {
        m_callbackCalled = true;
        m_lastResult     = result;
    }

    ModbusClientInterface::DoneCallback DoneCb()
    {
        return ModbusClientInterface::DoneCallback::create<ClientExchangeHelper, &ClientExchangeHelper::OnDone>(*this);
    }

    void ExpectTransmitThenReceive(::testing::StrictMock<ModbusRtuPortMock>& port)
    {
        EXPECT_CALL(port, Transmit(_, _)).WillOnce(DoAll(SaveArg<1>(&m_txCallback), Return(true)));
        EXPECT_CALL(port, Receive(_, _, _)).WillOnce(DoAll(SaveArg<0>(&m_rxBuffer), SaveArg<2>(&m_rxCallback), Return(true)));
    }

    void ExpectTransmitOnly(::testing::StrictMock<ModbusRtuPortMock>& port)
    {
        EXPECT_CALL(port, Transmit(_, _)).WillOnce(DoAll(SaveArg<1>(&m_txCallback), Return(true)));
    }

    void CompleteWithResponse(const uint8_t* frame, uint16_t length)
    {
        ASSERT_TRUE(static_cast<bool>(m_txCallback));
        m_txCallback(ModbusPortInterface::PortResult::NO_ERROR);

        ASSERT_TRUE(static_cast<bool>(m_rxCallback));
        ASSERT_GE(m_rxBuffer.size(), static_cast<size_t>(length));
        std::copy(frame, frame + length, m_rxBuffer.begin());
        m_rxCallback(ModbusPortInterface::PortResult::NO_ERROR, length);
    }

    void CompleteWithResponse(const std::vector<uint8_t>& frame)
    {
        CompleteWithResponse(frame.data(), static_cast<uint16_t>(frame.size()));
    }

    void CompleteTransmit(ModbusPortInterface::PortResult result)
    {
        ASSERT_TRUE(static_cast<bool>(m_txCallback));
        m_txCallback(result);
    }

    void CompleteReceive(ModbusPortInterface::PortResult result, uint16_t length = 0)
    {
        ASSERT_TRUE(static_cast<bool>(m_txCallback));
        m_txCallback(ModbusPortInterface::PortResult::NO_ERROR);
        ASSERT_TRUE(static_cast<bool>(m_rxCallback));
        m_rxCallback(result, length);
    }
};

#endif // FOKKER_MODBUS_CLIENT_TEST_HELPERS_H_
