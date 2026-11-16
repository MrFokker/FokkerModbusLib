#include "RTU_framer.h"
#include "client_test_helpers.h"
#include "modbus_client.h"
#include "modbus_port_mock.h"

#include <gtest/gtest.h>
#include <iomanip> // for std::hex and std::setw
#include <iostream>
#include <vector>

using ::testing::_;
using ::testing::DoAll;
using ::testing::Return;
using ::testing::SaveArg;

class RtuClientTestFixture : public ::testing::Test
{
  public:
    size_t                   m_capturedSize = 0;
    etl::array<uint8_t, 256> m_capturedBuffer{};

    ::testing::StrictMock<ModbusRtuPortMock> m_portMock;
    ModbusClient<RTUFramer>                  m_client{m_portMock};
    ClientExchangeHelper                     m_exchange;

    RtuClientTestFixture() : m_client(m_portMock)
    {
        ON_CALL(m_portMock, Transmit(_, _))
            .WillByDefault(DoAll(
                [this](etl::array_view<uint8_t> tx, const auto&) {
                    m_capturedSize = tx.size();
                    std::copy(tx.begin(), tx.end(), m_capturedBuffer.begin());
                },
                Return(true)));
    }
    void VerifyTransmitData(const uint8_t* expectedFrame)
    {
        for (size_t i = 0; i < m_capturedSize; ++i) {
            // Print each byte as two-digit hex with leading 0
            std::cout << std::hex << std::setfill('0') << std::setw(2) << static_cast<int>(m_capturedBuffer[i]) << " ";
        }
        std::cout << std::dec << std::endl; // back to decimal

        for (size_t i = 0; i < m_capturedSize; ++i) {
            EXPECT_EQ(m_capturedBuffer[i], expectedFrame[i]);
        }
    }

    static std::vector<uint8_t> WithCrc(std::initializer_list<uint8_t> aduWithoutCrc)
    {
        std::vector<uint8_t> frame(aduWithoutCrc);
        const uint16_t       crc = RTUFramer::CalcCRC16(frame.data(), frame.size());
        frame.push_back(ModbusDefinitions::LSB(crc));
        frame.push_back(ModbusDefinitions::MSB(crc));
        return frame;
    }
};

TEST_F(RtuClientTestFixture, ReadHoldingRegisters_Busy_after_request_send)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));
    uint16_t output[2] = {};

    EXPECT_FALSE(m_client.IsBusy());

    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, {});

    EXPECT_TRUE(m_client.IsBusy());
}

// Hardcoded happy flow tests
TEST_F(RtuClientTestFixture, ReadHoldingRegisters_Request1)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t output[2] = {0};
    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, {});

    // Full expected frame: UnitID, Function, StartAddr, Quantity, CRC16
    const uint8_t expectedFrame[] = {0x01, 0x03, 0x00, 0x10, 0x00, 0x02, 0xC5, 0xCE};
    VerifyTransmitData(expectedFrame);
}

TEST_F(RtuClientTestFixture, ReadHoldingRegisters_Request2)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t output[4] = {0};
    m_client.ReadHoldingRegisters(0x02, 0x0020, 4, output, {});

    // Full expected frame including CRC
    const uint8_t expectedFrame[] = {0x02, 0x03, 0x00, 0x20, 0x00, 0x04, 0x45, 0xF0};

    VerifyTransmitData(expectedFrame);
}

TEST_F(RtuClientTestFixture, ReadCoils_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t output = 0;
    m_client.ReadCoils(0x02, 0x0020, 4, &output, {});

    const uint8_t expectedFrame[] = {0x02, 0x01, 0x00, 0x20, 0x00, 0x04, 0x3C, 0x30};

    VerifyTransmitData(expectedFrame);
}

TEST_F(RtuClientTestFixture, ReadDiscreteInputs_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t output = 0;
    m_client.ReadDiscreteInputs(0x02, 0x0020, 4, &output, {});

    const uint8_t expectedFrame[] = {0x02, 0x02, 0x00, 0x20, 0x00, 0x04, 0x78, 0x30};

    VerifyTransmitData(expectedFrame);
}

TEST_F(RtuClientTestFixture, ReadInputRegisters_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t output[4] = {0};
    m_client.ReadInputRegisters(0x02, 0x0020, 4, output, {});

    const uint8_t expectedFrame[] = {0x02, 0x04, 0x00, 0x20, 0x00, 0x04, 0xF0, 0x30};

    VerifyTransmitData(expectedFrame);
}

TEST_F(RtuClientTestFixture, WriteSingleCoil_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    m_client.WriteSingleCoil(0x02, 0x0020, true, {});

    const uint8_t expectedFrame[] = {0x02, 0x05, 0x00, 0x20, 0xFF, 0x00, 0x8D, 0xC3};

    VerifyTransmitData(expectedFrame);
}

TEST_F(RtuClientTestFixture, WriteSingleRegister_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    m_client.WriteSingleRegister(0x02, 0x0020, 0x1234, {});

    const uint8_t expectedFrame[] = {0x02, 0x06, 0x00, 0x20, 0x12, 0x34, 0x85, 0x44};

    VerifyTransmitData(expectedFrame);
}

TEST_F(RtuClientTestFixture, WriteMultipleRegisters_Request)
{
    EXPECT_CALL(m_portMock, Transmit(_, _));

    uint16_t values[2] = {0x1234, 0x5678};
    m_client.WriteMultipleRegisters(0x02, 0x0020, 2, values, {});

    const uint8_t expectedFrame[] = {0x02, 0x10, 0x00, 0x20, 0x00, 0x02, 0x04, 0x12, 0x34, 0x56, 0x78, 0x85, 0xC7};

    VerifyTransmitData(expectedFrame);
}

TEST_F(RtuClientTestFixture, ReadHoldingRegisters_Response_copies_registers)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output[2] = {};
    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, m_exchange.DoneCb());

    m_exchange.CompleteWithResponse(WithCrc({0x01, 0x03, 0x04, 0x12, 0x34, 0x56, 0x78}));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
    EXPECT_FALSE(m_client.IsBusy());
    EXPECT_EQ(output[0], 0x1234);
    EXPECT_EQ(output[1], 0x5678);
}

TEST_F(RtuClientTestFixture, ReadInputRegisters_Response_copies_registers)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output[4] = {};
    m_client.ReadInputRegisters(0x02, 0x0020, 4, output, m_exchange.DoneCb());

    m_exchange.CompleteWithResponse(WithCrc({0x02, 0x04, 0x08, 0x00, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x04}));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
    EXPECT_EQ(output[0], 0x0001);
    EXPECT_EQ(output[1], 0x0002);
    EXPECT_EQ(output[2], 0x0003);
    EXPECT_EQ(output[3], 0x0004);
}

TEST_F(RtuClientTestFixture, DISABLED_ReadCoils_Response_copies_packed_bits)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output = 0;
    m_client.ReadCoils(0x02, 0x0020, 4, &output, m_exchange.DoneCb());

    m_exchange.CompleteWithResponse(WithCrc({0x02, 0x01, 0x01, 0x0D}));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
    EXPECT_EQ(output, 0x000D);
}

TEST_F(RtuClientTestFixture, DISABLED_ReadDiscreteInputs_Response_copies_packed_bits)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output = 0;
    m_client.ReadDiscreteInputs(0x02, 0x0020, 4, &output, m_exchange.DoneCb());

    m_exchange.CompleteWithResponse(WithCrc({0x02, 0x02, 0x01, 0x0D}));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
    EXPECT_EQ(output, 0x000D);
}

TEST_F(RtuClientTestFixture, WriteSingleRegister_Response_echo)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    m_client.WriteSingleRegister(0x02, 0x0020, 0x1234, m_exchange.DoneCb());

    m_exchange.CompleteWithResponse(WithCrc({0x02, 0x06, 0x00, 0x20, 0x12, 0x34}));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
    EXPECT_FALSE(m_client.IsBusy());
}

TEST_F(RtuClientTestFixture, WriteSingleCoil_Response_echo)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    m_client.WriteSingleCoil(0x02, 0x0020, true, m_exchange.DoneCb());

    m_exchange.CompleteWithResponse(WithCrc({0x02, 0x05, 0x00, 0x20, 0xFF, 0x00}));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
}

TEST_F(RtuClientTestFixture, WriteMultipleRegisters_Response_echo)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t values[2] = {0x1234, 0x5678};
    m_client.WriteMultipleRegisters(0x02, 0x0020, 2, values, m_exchange.DoneCb());

    m_exchange.CompleteWithResponse(WithCrc({0x02, 0x10, 0x00, 0x20, 0x00, 0x02}));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
}

TEST_F(RtuClientTestFixture, WriteMultipleCoils_Response_echo)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t values = 0x000D;
    m_client.WriteMultipleCoils(0x02, 0x0020, 4, &values, m_exchange.DoneCb());

    m_exchange.CompleteWithResponse(WithCrc({0x02, 0x0F, 0x00, 0x20, 0x00, 0x04}));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::NO_ERROR);
}

TEST_F(RtuClientTestFixture, Response_Exception_IllegalDataAddress)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output[2] = {};
    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, m_exchange.DoneCb());

    m_exchange.CompleteWithResponse(WithCrc({0x01, 0x83, 0x02}));

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::ERROR_RESPONSE);
    EXPECT_FALSE(m_client.IsBusy());
}

TEST_F(RtuClientTestFixture, Response_InvalidAdu_bad_crc)
{
    m_exchange.ExpectTransmitThenReceive(m_portMock);

    uint16_t output[2] = {};
    m_client.ReadHoldingRegisters(0x01, 0x0010, 2, output, m_exchange.DoneCb());

    auto response = WithCrc({0x01, 0x03, 0x04, 0x12, 0x34, 0x56, 0x78});
    response.back() ^= 0xFF;
    m_exchange.CompleteWithResponse(response);

    EXPECT_TRUE(m_exchange.m_callbackCalled);
    EXPECT_EQ(m_exchange.m_lastResult, ModbusClientInterface::Result::SHIT_HAPPEND);
}

TEST_F(RtuClientTestFixture, Receive_Timeout_reports_receive_error)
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

TEST_F(RtuClientTestFixture, Transmit_Error_reports_transmit_error)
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
