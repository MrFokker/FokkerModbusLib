#include "TCP_framer.h"
#include "client_test_helpers.h"
#include "modbus_client.h"
#include "modbus_port_mock.h"

#include <gtest/gtest.h>
#include <iomanip>
#include <iostream>

using ::testing::_;
using ::testing::DoAll;
using ::testing::Return;

class TcpClientTestFixture : public ::testing::Test
{
  public:
    size_t                   m_capturedSize = 0;
    etl::array<uint8_t, 256> m_capturedBuffer{};

    ::testing::StrictMock<ModbusRtuPortMock> m_portMock;
    ModbusClient<TCPFramer>                  m_client{m_portMock};
    ClientExchangeHelper                     m_exchange;

    TcpClientTestFixture() : m_client(m_portMock)
    {
        ON_CALL(m_portMock, Transmit(_, _))
            .WillByDefault(DoAll(
                [this](etl::array_view<uint8_t> tx, const auto&) {
                    m_capturedSize = tx.size();
                    std::copy(tx.begin(), tx.end(), m_capturedBuffer.begin());
                },
                Return(true)));
    }

    void VerifyTransmitData(const uint8_t* expectedFrame, size_t expectedSize)
    {
        for (size_t i = 0; i < m_capturedSize; ++i) {
            std::cout << std::hex << std::setfill('0') << std::setw(2) << static_cast<int>(m_capturedBuffer[i]) << " ";
        }
        std::cout << std::dec << std::endl;

        ASSERT_EQ(m_capturedSize, expectedSize);

        for (size_t i = 0; i < expectedSize; ++i) {
            EXPECT_EQ(m_capturedBuffer[i], expectedFrame[i]);
        }
    }
};

TEST_F(TcpClientTestFixture, ReadHoldingRegisters_Busy_after_request_send)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));
    uint16_t output[2] = {};

    EXPECT_FALSE(m_client.IsBusy());

    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, {});

    EXPECT_TRUE(m_client.IsBusy());
}

TEST_F(TcpClientTestFixture, ReadHoldingRegisters_Request1)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t output[2] = {};

    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, {});

    // Transaction: 0x0001
    // Protocol:   0x0000
    // Length:     0x0006
    // Unit:       0x01
    // Function:   0x03
    const uint8_t expectedFrame[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x01, 0x03, 0x00, 0x10, 0x00, 0x02};

    VerifyTransmitData(expectedFrame, sizeof(expectedFrame));
}

TEST_F(TcpClientTestFixture, ReadHoldingRegisters_Request2)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t output[4] = {};

    m_client.ReadHoldingRegisters(0x02, 0x0020, 4, output, {});

    const uint8_t expectedFrame[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x02, 0x03, 0x00, 0x20, 0x00, 0x04};

    VerifyTransmitData(expectedFrame, sizeof(expectedFrame));
}

TEST_F(TcpClientTestFixture, ReadCoils_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t output = 0;

    m_client.ReadCoils(0x02, 0x0020, 4, &output, {});

    const uint8_t expectedFrame[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x02, 0x01, 0x00, 0x20, 0x00, 0x04};

    VerifyTransmitData(expectedFrame, sizeof(expectedFrame));
}

TEST_F(TcpClientTestFixture, ReadDiscreteInputs_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t output = 0;

    m_client.ReadDiscreteInputs(0x02, 0x0020, 4, &output, {});

    const uint8_t expectedFrame[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x02, 0x02, 0x00, 0x20, 0x00, 0x04};

    VerifyTransmitData(expectedFrame, sizeof(expectedFrame));
}

TEST_F(TcpClientTestFixture, ReadInputRegisters_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t output[4] = {};

    m_client.ReadInputRegisters(0x02, 0x0020, 4, output, {});

    const uint8_t expectedFrame[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x02, 0x04, 0x00, 0x20, 0x00, 0x04};

    VerifyTransmitData(expectedFrame, sizeof(expectedFrame));
}

TEST_F(TcpClientTestFixture, WriteSingleCoil_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    m_client.WriteSingleCoil(0x02, 0x0020, true, {});

    const uint8_t expectedFrame[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x02, 0x05, 0x00, 0x20, 0xFF, 0x00};

    VerifyTransmitData(expectedFrame, sizeof(expectedFrame));
}

TEST_F(TcpClientTestFixture, WriteSingleRegister_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    m_client.WriteSingleRegister(0x02, 0x0020, 0x1234, {});

    const uint8_t expectedFrame[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x02, 0x06, 0x00, 0x20, 0x12, 0x34};

    VerifyTransmitData(expectedFrame, sizeof(expectedFrame));
}

TEST_F(TcpClientTestFixture, WriteMultipleRegisters_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t values[2] = {0x1234, 0x5678};

    m_client.WriteMultipleRegisters(0x02, 0x0020, 2, values, {});

    // Length = Unit + Function + Addr + Quantity + ByteCount + Data
    //        = 1 + 1 + 2 + 2 + 1 + 4 = 11 = 0x000B
    const uint8_t expectedFrame[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x0B, 0x02, 0x10, 0x00, 0x20, 0x00, 0x02, 0x04, 0x12, 0x34, 0x56, 0x78};

    VerifyTransmitData(expectedFrame, sizeof(expectedFrame));
}

TEST_F(TcpClientTestFixture, ReadHoldingRegisters_Response_copies_registers)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output[2] = {};
    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, m_exchange.DoneCb());

    // MBAP length = unit + PDU (fc, byte count, 2 registers) = 7
    const uint8_t response[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x07, 0x01, 0x03, 0x04, 0x12, 0x34, 0x56, 0x78};
    m_exchange.CompleteWithResponse(response, sizeof(response));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
    EXPECT_FALSE(m_client.IsBusy());
    EXPECT_EQ(output[0], 0x1234);
    EXPECT_EQ(output[1], 0x5678);
}

TEST_F(TcpClientTestFixture, ReadInputRegisters_Response_copies_registers)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output[4] = {};
    m_client.ReadInputRegisters(0x02, 0x0020, 4, output, m_exchange.DoneCb());

    const uint8_t response[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x0B, 0x02, 0x04, 0x08, 0x00, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x04};
    m_exchange.CompleteWithResponse(response, sizeof(response));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
    EXPECT_EQ(output[0], 0x0001);
    EXPECT_EQ(output[1], 0x0002);
    EXPECT_EQ(output[2], 0x0003);
    EXPECT_EQ(output[3], 0x0004);
}

TEST_F(TcpClientTestFixture, DISABLED_ReadCoils_Response_copies_packed_bits)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output = 0;
    m_client.ReadCoils(0x02, 0x0020, 4, &output, m_exchange.DoneCb());

    // 4 coils packed in 1 byte: bits 0, 2, 3 set
    const uint8_t response[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x04, 0x02, 0x01, 0x01, 0x0D};
    m_exchange.CompleteWithResponse(response, sizeof(response));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
    EXPECT_EQ(output, 0x000D);
}

TEST_F(TcpClientTestFixture, DISABLED_ReadDiscreteInputs_Response_copies_packed_bits)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output = 0;
    m_client.ReadDiscreteInputs(0x02, 0x0020, 4, &output, m_exchange.DoneCb());

    const uint8_t response[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x04, 0x02, 0x02, 0x01, 0x0D};
    m_exchange.CompleteWithResponse(response, sizeof(response));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
    EXPECT_EQ(output, 0x000D);
}

TEST_F(TcpClientTestFixture, WriteSingleRegister_Response_echo)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    m_client.WriteSingleRegister(0x02, 0x0020, 0x1234, m_exchange.DoneCb());

    const uint8_t response[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x02, 0x06, 0x00, 0x20, 0x12, 0x34};
    m_exchange.CompleteWithResponse(response, sizeof(response));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
    EXPECT_FALSE(m_client.IsBusy());
}

TEST_F(TcpClientTestFixture, WriteSingleCoil_Response_echo)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    m_client.WriteSingleCoil(0x02, 0x0020, true, m_exchange.DoneCb());

    const uint8_t response[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x02, 0x05, 0x00, 0x20, 0xFF, 0x00};
    m_exchange.CompleteWithResponse(response, sizeof(response));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
}

TEST_F(TcpClientTestFixture, WriteMultipleRegisters_Response_echo)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t values[2] = {0x1234, 0x5678};
    m_client.WriteMultipleRegisters(0x02, 0x0020, 2, values, m_exchange.DoneCb());

    const uint8_t response[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x02, 0x10, 0x00, 0x20, 0x00, 0x02};
    m_exchange.CompleteWithResponse(response, sizeof(response));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
}

TEST_F(TcpClientTestFixture, WriteMultipleCoils_Response_echo)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t values = 0x000D;
    m_client.WriteMultipleCoils(0x02, 0x0020, 4, &values, m_exchange.DoneCb());

    const uint8_t response[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x02, 0x0F, 0x00, 0x20, 0x00, 0x04};
    m_exchange.CompleteWithResponse(response, sizeof(response));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
}

TEST_F(TcpClientTestFixture, Response_Exception_IllegalDataAddress)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output[2] = {};
    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, m_exchange.DoneCb());

    const uint8_t response[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x03, 0x01, 0x83, 0x02};
    m_exchange.CompleteWithResponse(response, sizeof(response));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::ERROR_RESPONSE);
    EXPECT_FALSE(m_client.IsBusy());
}

TEST_F(TcpClientTestFixture, Response_InvalidAdu_wrong_protocol_id)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output[2] = {};
    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, m_exchange.DoneCb());

    const uint8_t response[] = {0x00, 0x01, 0x00, 0x01, 0x00, 0x07, 0x01, 0x03, 0x04, 0x12, 0x34, 0x56, 0x78};
    m_exchange.CompleteWithResponse(response, sizeof(response));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::SHIT_HAPPEND);
}

TEST_F(TcpClientTestFixture, Receive_Timeout_reports_receive_error)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);
    EXPECT_CALL(m_portMock, Cleanup());

    uint16_t output[2] = {};
    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, m_exchange.DoneCb());

    m_exchange.CompleteReceive(ModbusPortInterface::PortResult::TIMEOUT_ERROR);

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::RECEIVE_ERROR);
    EXPECT_FALSE(m_client.IsBusy());
}

TEST_F(TcpClientTestFixture, Transmit_Error_reports_transmit_error)
{
    m_exchange.ExpectTransmitOnly(m_portMock);
    EXPECT_CALL(m_portMock, Cleanup());

    uint16_t output[2] = {};
    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, m_exchange.DoneCb());

    m_exchange.CompleteTransmit(ModbusPortInterface::PortResult::OVERLOAD_ERROR);

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::TRANSMIT_ERROR);
    EXPECT_FALSE(m_client.IsBusy());
}